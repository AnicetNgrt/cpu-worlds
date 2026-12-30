#pragma once
#include "parts.hpp"
// Included inside peri::geo after terrane.hpp. Pelagos' shared lithosphere
// is solved once on a closed, folded octahedral mesh. No camera, world
// clock or random process participates in its construction.
namespace lithosphere {
constexpr int N=352,count=N*N,width=N+2;
constexpr int scale=4,S=N*scale,row=S+2;
constexpr int knots[][6]={
    {-965,760,3907,3843,-1933,-1919},
    {1273,-288,3883,-3992,1809,366},
    {-2208,-973,3310,675,733,-3403},
    {257,2396,3312,-4251,1832,127},
    {856,-2381,3221,295,-1845,169},
    {-3046,1013,2544,2243,-1397,-1892},
    {2512,1388,2923,82,2784,3094},
    {-1643,-2892,2390,-115,1353,2064},
    {-648,3404,2184,2658,-1626,3118},
    {2710,-1953,2370,-558,2984,-550},
    {-3812,-268,1474,-557,1581,-3129},
    {1893,3180,1756,4716,-1847,3760},
    {457,-3745,1594,1017,3176,-4009},
    {-3269,2315,854,270,-814,1103},
    {3844,-209,1397,-3452,210,-3099},
    {-2752,-2972,609,-330,-2300,-3333},
    {423,4038,541,254,4046,1064},
    {2487,-3204,573,-2212,158,-2839},
    {-4024,702,-304,-428,-4253,-1155},
    {3290,2437,146,669,3864,-2248},
    {-935,-3978,-287,-1355,-307,-2491},
    {-1343,3805,-702,-1972,-3779,-1801},
    {3929,-1122,-280,1121,4684,-801},
    {-3408,-1901,-1244,1221,2745,2137},
    {2168,3296,-1102,752,2253,-1089},
    {1471,-3642,-1164,2914,-71,-1239},
    {-3127,1812,-1928,1927,4986,-3987},
    {3747,581,-1548,-3301,-1108,-3803},
    {-1883,-2869,-2235,1607,-3555,2076},
    {8,3291,-2438,-1836,630,-2763},
    {2810,-2082,-2132,2546,2655,-3909},
    {-2806,-464,-2948,4063,-2444,-439},
    {2269,2050,-2724,78,1189,-395},
    {453,-2765,-2988,-3196,-2149,-3575},
    {-1053,1914,-3465,-3514,-1480,-3849},
    {2377,-274,-3324,1314,-2787,-375},
    {-1027,-883,-3866,539,3079,-1074},
    {669,859,-3949,460,1800,-2252}
};
// Plate poles (above) use 12 fractional bits. The observations below
// fix pre-existing local profiles on the 16 river reaches and eight
// surveyed biomes. Unit directions are in millionths of a radius.
constexpr int soundings[][3]={
    {-460425,-30355,887179},
    {-539710,581762,608495},
    {-680275,363584,636422},
    {-503904,169364,846993},
    {-556540,471100,684345},
    {-504430,675056,538378},
    {-853258,-425418,301612},
    {-326304,424052,844811},
    {-620510,36509,783349},
    {-916664,-333901,219630},
    {-802781,-130977,581711},
    {-423346,617123,663278},
    {-750193,17844,660978},
    {-905740,-262093,333080},
    {-391290,278058,877255},
    {-871537,-211040,442589},
    {-920295,380295,-91830},
    {-711340,352708,-607941},
    {-627728,291764,-721687},
    {-460168,-30011,887324},
    {-895006,435665,-95712},
    {-546867,787580,283997},
    {-830372,292832,474059},
    {-802607,184671,567203}
};
inline int rounded(double x){return int(std::floor(x+.5));}
inline int fold(int x,int y){
    if(x<0||x>=N){x=x<0?-1-x:2*N-1-x;y=N-1-y;}
    if(y<0||y>=N){y=y<0?-1-y:2*N-1-y;x=N-1-x;}
    return y*N+x;
}
inline double platform(double x,double y,double z){
    double h=7590.,warp=0.,plate=0.;
    for(int k=0;k<2;k++){
        const auto& b=basis[k];
        double w=-wavelength[k]*1.e7;
        double u=(x*b[0]+y*b[1]+z*b[2])/w+.391*warp;
        double v=(x*b[3]+y*b[4]+z*b[5])/w-.277*warp;
        double l=(x*b[6]+y*b[7]+z*b[8])/w+.197*warp;
        double i=std::floor(u),j=std::floor(v),m=std::floor(l);
        uint32_t hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ+
                      uint32_t(6420+k*231)*0x29184e6du;
        warp=scalar(0,hash,u-i,v-j,l-m).h;
        h+=warp*height[k];plate+=warp*basinWeight[k];
    }
    return h+basinDepth*(terrane::smooth01((plate-basinEdge)/basinRange)-1.)+
           terrane::height(x,y,z,plate);
}
inline int pole(int q){return q<0?-1:1;}
struct Node {
    int base,bed,area,moist,rain,flow,solid,mask,stress,thrust,runoff,clay;
    int x,y,z,wind,edge[8];
    int filled,receiver,rank;
};
struct Epoch {
    int64_t cut=0,deposit=0,yield=0,rain=0,outlet=0;
    int roots=0,broken=0,depth=0;
};
constexpr int epochs=8;
struct Atlas {
    alignas(64) uint32_t datum[width*width];
    // Sender-independent report from the last hydraulic epoch. The
    // renderer receives runoff, water supply, deposited mass and stress.
    alignas(64) uint32_t water[row*row];
    Epoch log[epochs];
    int32_t gauge[width*width]{};
    // An annual soil-water reserve carried forward by the final epoch.
    // The pilot and renderer reconstruct it from the very same drainage.
    alignas(64) uint32_t soil[width*width];
    IN_FRAME Atlas()
#ifdef PART_FRAME
    {
        std::vector<Node> mesh(count);
        for(int p=0;p<count;p++){
            auto& m=mesh[p];
            int i=p%N,j=p/N;
            int a=2*i+1-N,b=2*j+1-N,c=N-std::abs(a)-std::abs(b);
            if(c<0){int t=a;a=pole(a)*(N-std::abs(b));b=pole(b)*(N-std::abs(t));}
            double r=N/std::sqrt(double(a*a+b*b+c*c));
            double x=a*r/N,y=c*r/N,z=b*r/N;
            m.x=rounded(x*4096);m.y=rounded(y*4096);m.z=rounded(z*4096);
            // The normalization Jacobian of the planar parameterization.
            m.area=rounded(4*r*r*r);
            m.base=rounded(platform(x*1.e7,y*1.e7,z*1.e7));
            int first=-33554432,second=first,one=0,two=0;
            for(int t=0;t<int(sizeof(knots)/sizeof(knots[0]));t++){
                const auto& k=knots[t];
                int score=m.x*k[0]+m.y*k[1]+m.z*k[2];
                if(score>first){two=one;second=first;one=t;first=score;}
                else if(score>second){second=score;two=t;}
            }
            const auto& f=knots[one];const auto& g=knots[two];
            // Project the relative velocity of the two rigid plates onto
            // the normal of their common spherical Voronoi boundary.
            int dx=g[0]-f[0],dy=g[1]-f[1],dz=g[2]-f[2];
            int u=f[3]-g[3],v=f[4]-g[4],w=f[5]-g[5];
            double d=std::sqrt(double(dx*dx+dy*dy+dz*dz));
            double speed=((v*z-w*y)*dx+(w*x-u*z)*dy+(u*y-v*x)*dz)/(4096*d);
            double rim=terrane::smooth01(1-(first-second)/(.079*4096*d));
            double compression=rim*terrane::smooth01((speed+.09)/1.21);
            double extension=rim*terrane::smooth01((.03-speed)/1.44);
            m.thrust=rounded(2180*compression-1370*extension);
            m.stress=rounded(55*compression+19*extension);
            int k=0;
            for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)if(u||v)m.edge[k++]=fold(i+u,j+v);
        }
        // Resist an abrupt plate switch at triple junctions. Apply the
        // diffuse load, then let rain remove rock and redeposit sediment.
        std::vector<int> tmp(count),next(count),order(count);
        auto diffuse=[&](auto field){
            for(int p=0;p<count;p++){
                int sum=8*(mesh[p].*field);
                for(int q:mesh[p].edge)sum+=mesh[q].*field;
                tmp[p]=rounded(sum/16.);
            }
            for(int p=0;p<count;p++)mesh[p].*field=tmp[p];
        };
        for(int k=0;k<3;k++){diffuse(&Node::thrust);diffuse(&Node::stress);}
        for(int p=0;p<count;p++){
            auto& m=mesh[p];m.bed=m.base+m.thrust;
            int best=-33554432,east=std::abs(m.y)>1911&&std::abs(m.y)<3464?1:-1;
            for(int q:m.edge){
                const auto& b=mesh[q];
                int dot=east*(b.z*m.x-b.x*m.z);
                if(dot>best){best=dot;m.wind=q;}
            }
            m.moist=m.bed<7790?100:43;
        }
        // Single-receiver flow accumulates in descending spill order. A
        // bucket queue makes the integer tie breaks platform-independent.
        constexpr int slots=32768;
        std::vector<int> head(slots);
        for(int t=0;t<epochs;t++){
            auto& stats=log[t];
            std::fill(head.begin(),head.end(),-1);
            auto add=[&](int p,int h,int q){
                auto& m=mesh[p];m.filled=h;m.receiver=q;
                next[p]=head[h];head[h]=p;
            };
            for(int p=0;p<count;p++){
                auto& m=mesh[p];const auto& up=mesh[m.wind];
                int lift=std::max(0,m.bed-up.bed);
                int loss=std::min(up.moist,5+lift/71);
                int arrival=std::min(100,up.moist+4);
                tmp[p]=m.bed<7790?100:arrival-loss;
                m.rain=m.area*(3+loss+up.moist/14);
                m.flow=m.rain;m.solid=0;m.filled=-1;
                stats.rain+=m.rain;
                if(m.bed<7470){add(p,7470,p);stats.roots++;}
            }
            int size=0;
            for(int h=7470;h<slots;h++)while(head[h]!=-1){
                int p=head[h];head[h]=next[p];
                auto& m=mesh[p];m.rank=size;order[size++]=p;
                for(int q:m.edge)if(mesh[q].filled<0)add(q,std::max(h+1,mesh[q].bed),p);
            }
            stats.broken=count-size;
            for(int k=size;k-->0;){
                int p=order[k];auto& m=mesh[p];m.moist=tmp[p];
                int receiver=m.receiver;
                if(receiver==p){
                    stats.outlet+=m.flow;
                    int deposit=std::min(108,m.solid/(2*m.area));
                    stats.deposit+=m.area*deposit;
                    stats.yield+=m.solid-m.area*deposit;
                    m.clay+=deposit;m.bed+=deposit;
                    continue;
                }
                // Compare metric slopes by squared cross multiplication.
                // Diagonals and the compressed polar cells are not equally long.
                double maxSlope=-1;
                for(int q:m.edge){
                    const auto& n=mesh[q];int dh=m.filled-n.filled;
                    if(dh<=0)continue;
                    int x=n.x-m.x,y=n.y-m.y,z=n.z-m.z;
                    double slope=double(dh)*dh/(x*x+y*y+z*z);
                    if(slope>maxSlope){maxSlope=slope;receiver=q;}
                }
                m.receiver=receiver;
                auto& down=mesh[receiver];
                if(down.rank>=k||down.filled>=m.filled)stats.broken++;
                int spill=m.filled-m.bed;
                int fall=std::max(0,m.bed-down.filled);
                int power=int(std::sqrt(double(m.flow)));
                int erode=std::min(fall/4,(power+7)*std::min(fall,2250)/590);
                int supply=m.solid+erode*m.area;
                int capacity=erode*m.area*3+(fall/29)*power;
                int settle=std::min(16+spill/3,std::max(0,supply-capacity)/(m.area*2));
                stats.depth=std::max(stats.depth,spill);
                stats.cut+=erode*m.area;stats.deposit+=settle*m.area;
                m.runoff+=m.flow;m.bed+=settle-erode;m.clay+=settle;
                down.flow+=m.flow;down.solid+=supply-settle*m.area;
            }
        }
        for(auto& m:mesh){
            double land=terrane::smooth01((m.bed-7160)/2750.);
            double rock=terrane::smooth01((m.bed-8240)/2650.);
            int slope=0;
            for(int q:m.edge)slope=std::max(slope,std::abs(m.bed-mesh[q].bed));
            double fractured=terrane::smooth01((slope-230)/1060.);
            int base=rounded(26+25*land+18*rock+19*fractured);
            int flats=std::min(15,m.clay/9);
            m.stress=std::clamp(base+m.stress-flats,21,96);
            m.thrust=m.bed-m.base;
        }
        for(int i=0;i<2;i++){diffuse(&Node::thrust);diffuse(&Node::stress);}
        int record=0;
        for(const auto& site:soundings){
            record++;
            double x=site[0],y=site[1],z=site[2],f=std::max(0.,-y);
            double d=std::abs(x)+std::abs(y)+std::abs(z);
            int i=int(std::floor((1+(x+(x<0?-f:f))/d)*(.5*N)-.5));
            int j=int(std::floor((1+(z+(z<0?-f:f))/d)*(.5*N)-.5));
            for(int y=j-2;y<=j+2;y++)for(int x=i-2;x<=i+2;x++){
                auto& m=mesh[fold(x,y)];
                if(m.mask==0)m.mask=record;
            }
        }
        for(int y=-1;y<=N;y++)for(int x=-1;x<=N;x++){
            const auto& m=mesh[fold(x,y)];
            auto slope=[&](int u,int v){

                int before=mesh[fold(x-u,y-v)].thrust;
                int after=mesh[fold(x+u,y+v)].thrust;
                // The two copies of a folded edge see opposite tangents.
                // Ties and saturation must both be symmetric.
                int magnitude=std::min(15,(std::abs(after-before)+72)/144);
                return unsigned(16+(after<before?-magnitude:magnitude));
            };
            gauge[(y+1)*width+x+1]=m.mask;
            int runoff=std::min(57,int(std::sqrt(double(m.flow)/m.area)*5));
            int reserve=33+2*m.moist+runoff+std::min(54,m.clay/2)-m.stress/3;
            soil[(y+1)*width+x+1]=std::clamp(reserve,0,255);
            datum[(y+1)*width+x+1]=uint32_t(m.thrust+8192)|(slope(1,0)<<14)|(slope(0,1)<<19)|
                                     (uint32_t(m.stress)<<24)|(uint32_t(m.mask!=0)<<31);
        }
        // Reconstruct each last-epoch spill segment inside the local
        // chart. A folded segment always uses the shortest neighbour
        // offset, including across both silhouettes of the south pole.
        std::vector<uint8_t> fan(S*S);
        auto bin=[](int x,int y){
            if(x<0||x>=S){x=x<0?-1-x:2*S-1-x;y=S-1-y;}
            if(y<0||y>=S){y=y<0?-1-y:2*S-1-y;x=S-1-x;}
            return y*S+x;
        };
        auto pack=[](float v){return unsigned(std::clamp(int(255.f*v+.5f),0,255));};
        for(int p=0;p<count;p++){
            const auto& m=mesh[p];
            if(p==m.receiver)continue;
            int x=p%N,y=p/N,dx=0,dy=0;
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)if(fold(x+i,y+j)==m.receiver){dx=i;dy=j;}
            int d2=dx*dx+dy*dy;
            if(!d2)continue;
            float flux=float(m.flow)/(16.f*m.area);
            float strength=flux/(flux+5.73f);
            float broad=.117f+.198f*strength;
            float w=1.f/(broad*broad);
            float bend=.00084f*std::clamp(float(mesh[m.receiver].bed-m.bed),-238.f,238.f);
            bend*=((m.x^m.y^m.z)&16)?1.f:-1.f;
            const int a=scale*dx,b=scale*dy;
            for(int j=std::min(b,0);j<std::max(b,0)+scale;j++)for(int i=std::min(a,0);i<std::max(a,0)+scale;i++){
                float u=(i+.5f)/scale-.5f,v=(j+.5f)/scale-.5f;
                float z=std::clamp((u*dx+v*dy)/d2,0.f,1.f);
                float turn=4.f*z*(1.f-z)*bend;
                u+=dy*turn-dx*z;v-=dx*turn+dy*z;
                float q=std::max(0.f,1.f-(u*u+v*v)*w);
                if(q<=0.f)continue;
                auto& f=fan[bin(x*scale+i,y*scale+j)];
                f=uint8_t(std::max(unsigned(f),pack(strength*q*(2.f-q))));
            }
        }
        // A 4x quadrature grid preserves a sub-cell floodplain signal in
        // oblique footprints. Atmospheric moisture and retained sediment
        // vary across adjacent watersheds, never by observer position.
        for(int y=0;y<S;y++)for(int x=0;x<S;x++){
            float u=(x+.5f)/scale-.5f,v=(y+.5f)/scale-.5f;
            int i=int(std::floor(u)),j=int(std::floor(v));
            u-=i;v-=j;
            auto& a=mesh[fold(i,j)];auto& b=mesh[fold(i+1,j)];
            auto& c=mesh[fold(i,j+1)];auto& d=mesh[fold(i+1,j+1)];
            auto area=[&](auto field){
                float p=a.*field+u*(b.*field-a.*field);
                float r=c.*field+u*(d.*field-c.*field);
                return p+(r-p)*v;
            };
            float flux=area(&Node::flow)/(area(&Node::area)*18.f);
            float clay=area(&Node::clay);
            float wet=area(&Node::moist)*.01f;
            float alluvium=clay/(clay+72.f);
            float pressure=area(&Node::stress)/96.f;
            float channel=.237f*flux/(flux+6.f)+.864f*fan[y*S+x]*(1.f/255.f);
            water[(y+1)*row+x+1]=pack(channel)|(pack(wet)<<8)|(pack(alluvium)<<16)|(pack(pressure)<<24);
        }
        auto ghost=[&](int x,int y){
            int p=bin(x,y);
            water[(y+1)*row+x+1]=water[(p/S+1)*row+p%S+1];
        };
        for(int t=-1;t<=S;t++){ghost(t,-1);ghost(t,S);ghost(-1,t);ghost(S,t);}
    }
#else
    ;
#endif
};
inline const Atlas& atlas(){static const Atlas a;return a;}

// The same bicubic surface serves the collision query and the ray
// kernel. Slopes for height in both chart axes are part of each word.
// Zero cross derivatives keep the tensor patch continuous between cells.
template<class T> struct Knot {T h,x,y,r,mark;};
inline Knot<double> read(uint32_t q,int unit){
    return {double(int(q&16383)-8192),double((int((q>>14)&31)-16)*unit),
            double((int((q>>19)&31)-16)*unit),double((q>>24)&127)*(1./80),double(q>>31)};
}
inline Knot<F> bedKnot(I q,float unit){
    // Changing each offset binary sign bit converts the signed
    // height and derivatives without changing the last two fields.
    I r=xori(q,ivec((1<<13)|(1<<18)|(1<<23)));
    F h=toF(_mm512_srai_epi32(_mm512_slli_epi32(r,18),18));
    F x=toF(_mm512_srai_epi32(_mm512_slli_epi32(r,13),27));
    F y=toF(_mm512_srai_epi32(_mm512_slli_epi32(r,8),27));
    return {h,x*unit,y*unit,toF(shr(muli(q,2),25))*(1.f/80),toF(shr(q,31))};
}
inline Knot<F> read(I index,const uint32_t* data,float unit){
#ifdef __AVX512F__
    I q=_mm512_i32gather_epi32(index,data,4);
#else
    I q=_mm512_i32gather_epi32(reinterpret_cast<const int*>(data),index,4);
#endif
    return bedKnot(q,unit);
}
template<class T> struct Result {T h,r,hx,hy,rx,ry;};
template<bool grad,class T> inline Result<T> hermite(T x,T y,Knot<T> a,Knot<T> b,Knot<T> c,Knot<T> d){
    T sx=x*x*(3-2*x),sy=y*y*(3-2*y),fx=x*(1-x),fy=y*(1-y);
    auto lerp=[](T a,T b,T s){return a+(b-a)*s;};
    T hx0=lerp(a.x,-b.x,x),hx1=lerp(c.x,-d.x,x);
    T hy0=lerp(a.y,-c.y,y),hy1=lerp(b.y,-d.y,y);
    T h0=lerp(a.h,b.h,sx)+hx0*fx,h1=lerp(c.h,d.h,sx)+hx1*fx;
    T r0=lerp(a.r,b.r,sx),r1=lerp(c.r,d.r,sx);
    Result<T> s;
    s.h=lerp(h0,h1,sy)+lerp(hy0,hy1,sx)*fy;
    s.r=lerp(r0,r1,sy);
    if constexpr(grad){
        T px0=(b.h-a.h)*(6*fx)+(1-2*x)*hx0-(b.x+a.x)*fx;
        T px1=(d.h-c.h)*(6*fx)+(1-2*x)*hx1-(d.x+c.x)*fx;
        T py0=(1-2*y)*hy0-(c.y+a.y)*fy;
        T py1=(1-2*y)*hy1-(d.y+b.y)*fy;
        s.hx=lerp(px0,px1,sy)+(hy1-hy0)*(6*fx*fy);
        s.hy=lerp(py0,py1,sx)+(h1-h0)*(6*fy);
        s.rx=lerp(b.r-a.r,d.r-c.r,sy)*(6*fx);
        s.ry=(r1-r0)*(6*fy);
    }
    return s;
}
// Pin only the local cross-sections around measured river reaches.
// The outboard annulus blends back over twenty-five kilometres.
constexpr double inner=9400.,outer=36200.;
struct Handle{
    double x,y,z,gain,scale,distance;
    int guide;
    Handle(double a,double b,double c,int cell){
        guide=atlas().gauge[cell];
        if(!guide){gain=1;scale=0;distance=1.e7;x=y=z=0;return;}
        const auto& s=soundings[guide-1];
        x=a-10.*s[0];y=b-10.*s[1];z=c-10.*s[2];
        distance=std::sqrt(x*x+y*y+z*z);
        double t=std::clamp((distance-inner)/(outer-inner),0.,1.);
        gain=t*t*(3-2*t);
        scale=6*t*(1-t)/std::max(1.,distance*(outer-inner));
    }
};
struct Query{
    int i,j;double x,y,u,v,r;
    Query(double a,double b,double c){
        r=1./(std::abs(a)+std::abs(b)+std::abs(c));
        double f=std::max(0.,-b);
        u=(a+(a<0?-f:f))*r;v=(c+(c<0?-f:f))*r;
        x=(1+u)*(.5*N)+.5;y=(1+v)*(.5*N)+.5;
        i=int(x);j=int(y);x-=i;y-=j;
    }
    int cell()const{return i+j*width;}
    template<bool grad> inline Result<double> eval(){
        const auto& chart=plates::pelagos();
        int stride=width,unit=72;
        const auto* table=atlas().datum;
        if(chart.bed){
            int n=int(chart.header->n);
            x=(1+u)*(.5*n)+.5;y=(1+v)*(.5*n)+.5;
            i=int(x);j=int(y);x-=i;y-=j;
            table=chart.bed;stride=n+2;unit=24;
        }
        const auto* q=table+i+j*stride;
        return hermite<grad>(x,y,read(q[0],unit),read(q[1],unit),read(q[stride],unit),read(q[stride+1],unit));
    }
};
inline double steer(double x,double y,double z){
    Query q(x,y,z);
    return Handle(x,y,z,q.cell()).gain;
}
inline double adjust(double x,double y,double z,double ridge){
    Query q(x,y,z);
    Handle a(x,y,z,q.cell());
    if(!a.gain)return 0;
    auto s=q.eval<false>();
    return a.gain*(s.h+(s.r-1.)*ridge);
}
struct Detail {
    F height=0,rough=1,modern=1;
    V rise=V(0),stress=V(0),dm=V(0);
    basin::Section pool;
};
struct CellWords {
    I a,b,c,d;
    static inline CellWords read(const uint32_t* words,I first,I last,int stride=0){
        // Each mip owns a disjoint interval. A shared first address
        // fixes its row stride and all four corners even in a mixed
        // packet. The folded bed instead has one fixed chart stride.
        int a;
        __builtin_memcpy(&a,&first,sizeof(a));
#ifdef __AVX512F__
        const bool same=_mm512_cmpeq_epi32_mask(first,ivec(a))==65535;
#else
        const bool same=_mm512_movemask_epi8(_mm512_cmpeq_epi32(first,ivec(a)))==-1;
#endif
        if(same){
            int b=a+stride;
            if(!stride)__builtin_memcpy(&b,&last,sizeof(b));
            return {ivec(words[a]),ivec(words[a+1]),ivec(words[b]),ivec(words[b+1])};
        }
        // All three tables have guard columns. Each horizontal
        // pair belongs to one contiguous two-word window even
        // on the seam. Split the rows without changing lane order.
        auto row=[&](I index,I& a,I& b){
#ifdef __AVX512F__
            I lo=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(index,0),words,4);
            I hi=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(index,1),words,4);
            I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
            a=_mm512_permutex2var_epi32(lo,even,hi);
            b=_mm512_permutex2var_epi32(lo,addi(even,ivec(1)),hi);
#else
            auto p=reinterpret_cast<const long long*>(words);
            I lo=_mm512_i32gather_epi64(p,_mm512_castsi256_si128(index),4);
            I hi=_mm512_i32gather_epi64(p,_mm512_extracti128_si512(index,1),4);
            auto even=_mm512_shuffle_ps(_mm512_castsi256_ps(lo),_mm512_castsi256_ps(hi),_MM_SHUFFLE(2,0,2,0));
            auto odd=_mm512_shuffle_ps(_mm512_castsi256_ps(lo),_mm512_castsi256_ps(hi),_MM_SHUFFLE(3,1,3,1));
            a=_mm512_permute4x64_epi64(_mm512_castps_si512(even),_MM_SHUFFLE(3,1,2,0));
            b=_mm512_permute4x64_epi64(_mm512_castps_si512(odd),_MM_SHUFFLE(3,1,2,0));
#endif
        };
        CellWords c;
        row(first,c.a,c.b);
        row(last,c.c,c.d);
        return c;
    }
};
struct Location {
    Vec dh,dr,du,dv,ds,near,dm,anchor,parcel;
    double xyz[3];
    int guide=0;
    float modern=1;
    double evolved=1,amplitude=1;
    float h=0,relief=1,ridge=0,quiet=0;
    float startX,startY;
    float seam;
    Vec side,correction,compression;
    int i0,j0;
    int extent=N;
    Vec curvature{},compressionCurve{};
    bool polynomial=false;
    // The local bed and its roughness are cubic Hermite polynomials
    // within a chart cell. Estimate their second derivatives once, in
    // texel coordinates and double precision. This is only called on a
    // camera, never on a tree, survey point or terrain contact query.
    void prepare(){
        polynomial=false;
        if(!plates::pelagos().bed||evolved<1.||seam<40.f)return;
        const int stride=extent+2;
        auto at=plates::pelagos().bed+i0+j0*stride;
        auto sample=[&](double x,double y){
            return hermite<true>(x,y,read(at[0],24),read(at[1],24),read(at[stride],24),read(at[stride+1],24));
        };
        constexpr double step=1./65536.;
        auto p=sample(startX+step,startY),q=sample(startX-step,startY);
        auto u=sample(startX,startY+step),v=sample(startX,startY-step);
        auto dx=[](double a,double b){return float((a-b)*(.5/step));};
        compressionCurve={dx(p.rx,q.rx),dx(p.ry,q.ry),dx(u.ry,v.ry)};
        curvature={dx(p.hx,q.hx)+ridge*compressionCurve.x,
                   dx(p.hy,q.hy)+ridge*compressionCurve.y,
                   dx(u.hy,v.hy)+ridge*compressionCurve.z};
        polynomial=true;
    }
    double init(double a,double b,double c,double fold){
        polynomial=false;
        Query q(a,b,c);
        Handle pin(a,b,c,q.cell());
        const auto& chart=plates::pelagos();
        extent=chart.bed?int(chart.header->n):N;
        auto s=q.eval<true>();
        guide=pin.guide;
        modern=float(pin.gain);
        evolved=pin.gain;amplitude=1.+pin.gain*(s.r-1.);
        near={float(pin.x),float(pin.y),float(pin.z)};
        dm={float(pin.x*pin.scale),float(pin.y*pin.scale),float(pin.z*pin.scale)};
        anchor={float(a),float(b),float(c)};
        auto cell=[](double metres){
            double f=metres*(1./128.);
            return float(f-32.*int(f*(1./32.)));
        };
        parcel={cell(a),cell(b),cell(c)};
        xyz[0]=a;xyz[1]=b;xyz[2]=c;
        double x=a<0?-1:1,y=b<0?-1:1,z=c<0?-1:1;
        double l=q.r*(.5*extent);
        seam=float(std::min({std::abs(a),std::abs(b),std::abs(c)}));
        side={float(x),float(y),float(z)};
        if(seam<45.f){
            // A short displacement can cross one or more sign planes of
            // the folded chart. Transport the sample into the adjoining
            // face before taking a camera-relative linear increment.
            auto edge=[&](double dx,double dy){
                double axis=l*(x*dx+z*dy);
                double denominator=2*l*(q.u*dx+q.v*dy);
                float horizontal=float((b<0?2*axis:0)-denominator);
                return Vec{horizontal,float(axis-denominator),horizontal};
            };
            correction=edge(s.hx,s.hy);compression=edge(s.rx,s.ry);
        }
        du={float((1-x*q.u)*l),float(((b<0?-x:0)-y*q.u)*l),float(-z*q.u*l)};
        dv={float(-x*q.v*l),float(((b<0?-z:0)-y*q.v)*l),float((1-z*q.v)*l)};
        ds={float(x*q.r),float(y*q.r),float(z*q.r)};
        dh={float(s.hx*du.x+s.hy*dv.x),float(s.hx*du.y+s.hy*dv.y),float(s.hx*du.z+s.hy*dv.z)};
        dr={float(s.rx*du.x+s.ry*dv.x),float(s.rx*du.y+s.ry*dv.y),float(s.rx*du.z+s.ry*dv.z)};
        auto modulate=[&](float& x,float& y,float u){
            x=modern*x+u*float(s.h);y=modern*y+u*float(s.r-1.);
        };
        modulate(dh.x,dr.x,dm.x);modulate(dh.y,dr.y,dm.y);modulate(dh.z,dr.z,dm.z);
        quiet=float(std::max(0.,inner-pin.distance-2));
        i0=q.i;j0=q.j;startX=float(q.x);startY=float(q.y);
        h=float(s.h*pin.gain);relief=float(1.+pin.gain*(s.r-1.));ridge=float(fold);
        return pin.gain*(s.h+(s.r-1.)*fold);
    }
    template<bool shading> inline Detail sample(V up,V p,F distance)const{
        Detail out;
        if(quiet>0&&all(distance<quiet)){out.modern=0;return out;}
        out.modern=sat(modern+dot(V(dm),p));
        if constexpr(shading)out.dm=mask(V(dm),(out.modern>0)&(out.modern<1));
        F nearHeight=dot(V(dh),p),nearRough=dot(V(dr),p);
        V motion=V(dh),roughness=V(dr);
        if(seam<45.f){
            V t=-(V(anchor)+p)*V(side);
            V excess(hi(0,t.x),hi(0,t.y),hi(0,t.z));
            nearHeight=nearHeight+dot(excess,V(correction));
            nearRough=nearRough+dot(excess,V(compression));
            if constexpr(shading){
                V sign=V(side)*V(sel(t.x>0,1.f,0.f),sel(t.y>0,1.f,0.f),sel(t.z>0,1.f,0.f));
                motion=motion-sign*V(correction);
                roughness=roughness-sign*V(compression);
            }
        }
        out.height=nearHeight+nearRough*ridge;
        out.rough=relief+nearRough;
        if constexpr(shading){out.rise=motion+roughness*ridge;out.stress=roughness;}
        if(polynomial&&any(distance<38.f)){
            F div=1.f/hi(.1f,1.f+dot(V(ds),p));
            F x=dot(V(du),p)*div,y=dot(V(dv),p)*div;
            F loX=x*curvature.x+y*curvature.y,loY=x*curvature.y+y*curvature.z;
            F moX=x*compressionCurve.x+y*compressionCurve.y,moY=x*compressionCurve.y+y*compressionCurve.z;
            F base=out.height*div,rough=nearRough*div;
            // The Taylor approximation belongs only to nearby
            // lanes. Feeding its far extrapolation into a rounded
            // unit blend can change an unrelated ray's final normal.
            const auto local=distance<38.f;
            const bool close=all(local);
            auto choose=[&](auto value,auto old){return close?value:sel(local,value,old);};
            out.height=choose(base+.5f*(x*loX+y*loY),out.height);
            out.rough=choose(relief+(rough+.5f*(x*moX+y*moY)),out.rough);
            if constexpr(shading){
                V a=V(du)-V(ds)*x,b=V(dv)-V(ds)*y;
                out.rise=choose(((out.rise-V(ds)*base)+a*loX+b*loY)*div,out.rise);
                out.stress=choose(((out.stress-V(ds)*rough)+a*moX+b*moY)*div,out.stress);
            }
        }
        // The local chart is valid only on its own octant. A near
        // ray crossing a sign plane needs the folded address too.
        if(seam>=9.f&&!any(distance>8)){
            if(plates::pelagos().bed){
                F inv=1/hi(.1f,1+dot(V(ds),p));
                F dx=startX+dot(V(du),p)*inv,dy=startY+dot(V(dv),p)*inv;
                F si=floorF(dx),sj=floorF(dy);
                // A 4096² chart plus ghost cells exceeds the consecutive
                // integers of float. Form every row address in integers,
                // including the nearby branch used only for reservoirs.
                I index=addi(toI(lo(extent,hi(0,si+float(i0)))),
                             muli(toI(lo(extent,hi(0,sj+float(j0)))),extent+2));
                basin::gather<shading>(out.pool,index,dx-si,dy-sj,out.modern,V(du),V(dv),out.dm);
            }
            return out;
        }
        V n=up+p*1.e-7f;
        F scale=1/hi(1.e-6f,absF(n.x)+absF(n.y)+absF(n.z));
        F xsign=sel(n.x<0,-1.f,1.f),ysign=sel(n.y<0,-1.f,1.f),zsign=sel(n.z<0,-1.f,1.f);
        F f=hi(0,-n.y),u=(n.x+f*xsign)*scale,v=(n.z+f*zsign)*scale;
        // A sign plane is also a fold of the octahedral atlas.
        // Continue in the same split chart even when a ray crosses a
        // fold. For a coordinate a that changes sign, |a| gains twice
        // the overshoot relative to a linear continuation. The lower
        // hemisphere fold adds max(0,-y), hence one y correction.
        V position=V(anchor)+p;
        auto local=(position.x*side.x>0)&(position.y*side.y>0)&(position.z*side.z>0);
        F tx=dot(V(du),p),ty=dot(V(dv),p),div=1+dot(V(ds),p);
        F ax=i0,ay=j0;
        F x,y;
        if(all(local)){
            F inv=1/hi(.1f,div);
            x=startX+tx*inv;
            y=startY+ty*inv;
        }else{
            V cross=-position*V(side);
            F ex=hi(0,cross.x),ey=hi(0,cross.y),ez=hi(0,cross.z);
            F excess=2.f*(ex+ey+ez);
            float r=std::abs(ds.x),half=r*(.5f*extent);
            F inv=1/hi(.1f,div+excess*r);
            F dx=startX+(tx+(2.f*ex+ey)*(side.x*half)+excess*(du.z*side.z))*inv;
            F dy=startY+(ty+(2.f*ez+ey)*(side.z*half)+excess*(dv.x*side.x))*inv;
            auto flipX=sel(position.x<0,-1.f,1.f)*side.x<0;
            auto flipY=sel(position.z<0,-1.f,1.f)*side.z<0;
            x=sel(flipX,-dx,dx);y=sel(flipY,-dy,dy);
            ax=sel(flipX,float(extent+1-i0),float(i0));
            ay=sel(flipY,float(extent+1-j0),float(j0));
        }
        F si=floorF(x),sj=floorF(y),i=si+ax,j=sj+ay;
        x=x-si;y=y-sj;
        const int stride=extent+2;
        I index=addi(toI(lo(extent,hi(0,i))),muli(toI(lo(extent,hi(0,j))),stride));
        const auto& chart=plates::pelagos();
        const uint32_t* data=chart.bed?chart.bed:atlas().datum;
        const float unit=chart.bed?24.f:72.f;
        auto corners=CellWords::read(data,index,addi(index,ivec(stride)),stride);
        Knot<F> mark=bedKnot(corners.a,unit);
        auto s=hermite<shading>(x,y,mark,bedKnot(corners.b,unit),
                               bedKnot(corners.c,unit),bedKnot(corners.d,unit));
        F weight=1;
        V derivative(0);
        if(any(mark.mark>0)){
            V offset=V(near)+p;
            if(guide==0||any(distance>150000.f)){
                const auto* labels=atlas().gauge;
                I source=index;
                if(chart.bed){
                    F col=lo(N,hi(0,floorF((1+u)*(.5f*N)+.5f)));
                    F row=lo(N,hi(0,floorF((1+v)*(.5f*N)+.5f)));
                    source=toI(col+width*row);
                }
#ifdef __AVX512F__
                I id=_mm512_i32gather_epi32(source,labels,4);
#else
                I id=_mm512_i32gather_epi32(labels,source,4);
#endif
                I start=muli(toI(hi(0,toF(id)-1)),3);
                auto axis=[&](int k){
#ifdef __AVX512F__
                    I a=_mm512_i32gather_epi32(start,&soundings[0][k],4);
#else
                    I a=_mm512_i32gather_epi32(&soundings[0][k],start,4);
#endif
                    return toF(a)*10;
                };
                V alternate=V(anchor)+p-V(axis(0),axis(1),axis(2));
                offset=guide==0?alternate:sel(absF(toF(id)-float(guide))>.5f,alternate,offset);
            }
            F length=len(offset),u=sat((length-float(inner))*(1.f/float(outer-inner)));
            weight=sel(mark.mark>0,ease(u),1.f);
            if constexpr(shading)derivative=offset*mask((6*u*(1-u))/hi(1,length*float(outer-inner)),mark.mark>0);
        }
        F blend=smooth(8,38,distance);
        F amplitude=1+weight*(s.r-1);
        F height=(weight*s.h-h)+(amplitude-relief)*ridge;
        auto select=[&](F old,F value){return sel(distance>38,value,mix(old,value,blend));};
        out.height=select(out.height,height);out.rough=select(out.rough,amplitude);
        out.modern=select(out.modern,weight);
        if constexpr(shading){
            V sign(xsign,ysign,zsign);
            F k=scale*(.5e-7f*extent);
            V a=(V(1,sel(n.y<0,-xsign,0),0)-sign*u)*k;
            V b=(V(0,sel(n.y<0,-zsign,0),1)-sign*v)*k;
            V gradient=(a*s.hx+b*s.hy)*weight+derivative*s.h;
            V pressure=(a*s.rx+b*s.ry)*weight+derivative*(s.r-1);
            out.dm=mask(mix(out.dm,derivative,blend),(out.modern>0)&(out.modern<1));
            out.rise=mix(out.rise,gradient+pressure*ridge,blend);
            out.stress=mix(out.stress,pressure,blend);
            if(chart.bed){
                // A neighbouring distant sample cannot change the
                // map derivative used inside the eight metre branch.
                if(seam>=9.f&&!all(distance>8.f)){
                    a=sel(distance>8.f,a,V(du));
                    b=sel(distance>8.f,b,V(dv));
                }
                basin::gather<true>(out.pool,index,x,y,out.modern,a,b,out.dm);
            }
        }else if(chart.bed){
            basin::gather<false>(out.pool,index,x,y,out.modern,V(0),V(0),V(0));
        }
        return out;
    }
};
} // namespace lithosphere
