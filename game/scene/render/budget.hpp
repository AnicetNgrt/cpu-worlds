#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// The inverse land-cover problem is solved in equal-area coordinates.
// There is deliberately no Camera, view ray, resolution, screen parameter
// or renderer here. A cell is identified only by its world and address.
namespace peri::cover {
constexpr unsigned bare=0, stone=1, grass=2, tree=3, frost=4, species=5;
constexpr unsigned side=8, children=side*side, quantum=255;
struct Mass {
    uint8_t amount[species]{};
    unsigned operator[](unsigned j)const{return amount[j];}
    uint32_t pack()const{
        return uint32_t(amount[1])|(uint32_t(amount[2])<<8)|
               (uint32_t(amount[3])<<16)|(uint32_t(amount[4])<<24);
    }
    static Mass unpack(uint32_t q){
        unsigned rest=quantum;
        Mass m;
        for(unsigned j=1;j<species;++j){m.amount[j]=uint8_t(q);rest-=q&255;q>>=8;}
        m.amount[0]=uint8_t(rest);
        return m;
    }
    static Mass from(const float* shares){
        // Quantize once at the ecological root. Descendants balance exact
        // integers, so arbitrarily many levels cannot accumulate drift.
        float sum=0;
        for(unsigned i=0;i<species;++i)sum+=std::max(0.f,shares[i]);
        if(!(sum>0))return {{255,0,0,0,0}};
        Mass m;
        float occupied=0;
        int n=0;
        for(unsigned i=0;i<species;++i){
            occupied+=std::max(0.f,shares[i]);
            int next=std::min(int(quantum),int(occupied*(float(quantum)/sum)+.5f));
            m.amount[i]=uint8_t(next-n);
            n=next;
        }
        return m;
    }
};
struct Coord {double u,v;};
struct Direction {double x,y,z;};
constexpr double pi=3.1415926535897932384626433832795;
// Hemisphere diamonds have constant Jacobian. Unlike latitude bands,
// cells near the pole and cells at the equator have identical solid angle.
inline Coord map(Direction d){
    const double r=std::hypot(d.x,d.z);
    const double len=std::sqrt(d.y*d.y+r*r);
    const double a=std::atan2(std::abs(d.z),std::abs(d.x))*(2./pi);
    const double radius=r/std::sqrt(std::max(1.e-40,len*(len+std::abs(d.y))));
    const double u=radius*(1.-a),v=radius*a;
    return {.5+.5*std::copysign(d.y<0?1.-v:u,d.x),.5+.5*std::copysign(d.y<0?1.-u:v,d.z)};
}
inline Direction sphere(Coord p){
    double x=2*p.u-1,z=2*p.v-1;
    double sum=std::abs(x)+std::abs(z),r=sum>1?2.-sum:sum;
    double angle=(r>0?(sum>1?1.-std::abs(x):std::abs(z))/r:0)*(.5*pi);
    const double m=r*std::sqrt(std::max(0.,2.-r*r));
    return {std::copysign(m*std::cos(angle),x),(sum>1?-1.:1.)*(1-r*r),
            std::copysign(m*std::sin(angle),z)};
}
struct Index {
    int x,y;
    bool operator==(const Index& other)const{return x==other.x&&y==other.y;}
};
inline Index neighbor(int x,int y,int n){
    if(x<0||x>=n){x=x<0?-1-x:2*n-1-x;y=n-1-y;}
    if(y<0||y>=n){y=y<0?-1-y:2*n-1-y;x=n-1-x;}
    return {x,y};
}
inline uint32_t fieldSeed(int x,int y,uint32_t salt){
    uint32_t h=uint32_t(x)*0x1f123bb5u+uint32_t(y)*0xeda0b78bu+salt;
    h=(h^(h>>16))*0x7feb352du;
    h=(h^(h>>15))*0x846ca68bu;
    return h^(h>>16);
}
struct Environment {
    float exposure=0,water=0,stone=0;
};
inline Environment mix(Environment a,Environment b,float q){
    return {a.exposure+q*(b.exposure-a.exposure),a.water+q*(b.water-a.water),a.stone+q*(b.stone-a.stone)};
}
inline Environment climate(uint32_t h){
    const auto at=[](uint32_t w){return (float(w&1023)-511.5f)*(1.f/511.5f);};
    return {at(h),at(h>>10),at(h>>20)};
}
// Continuous correlated forcing. The 3x3 lattice is shared across the
// four adjacent pages, so one mountain aspect can cross cell boundaries.
struct Forcing {
    Environment sample[9];
    Forcing(Index p,int span,uint32_t salt){
        for(int y=0;y<3;y++)for(int x=0;x<3;x++){
            int u=2*p.x+x,v=2*p.y+y;
            if(u==0||u==span*2)v=std::min(v,2*span-v);
            if(v==0||v==span*2)u=std::min(u,2*span-u);
            sample[3*y+x]=climate(fieldSeed(u,v,salt));
        }
    }
    static float bend(float t){return t*t*(3-2*t);}
    Environment at(int x,int y)const{
        float u=(x+.5f)*.25f,v=(y+.5f)*.25f;
        int a=int(u),b=int(v);
        float i=bend(u-a),j=bend(v-b);
        auto* p=sample+a+b*3;
        return mix(mix(p[0],p[1],i),mix(p[3],p[4],i),j);
    }
};
struct alignas(64) Patch {
    uint32_t pixels[children]{};
    Mass at(int x,int y)const{return Mass::unpack(pixels[x+8*y]);}
    struct Sums {
        unsigned counts[species]{};
        void add(Mass m){for(unsigned j=0;j<species;j++)counts[j]+=m[j];}
    };
    Sums integrate()const{
        Sums s;
        for(auto q:pixels)s.add(Mass::unpack(q));
        return s;
    }
    // A clamped response gives more territory to locations with high
    // suitability. A single level is solved against the regional quota.
    // Quantization uses cumulative residuals and preserves both margins:
    // each pixel holds exactly 255 units and each material totals exactly
    // 64 times the amount in the parent, including rare constituents.
    static void settle(unsigned budget,const float* score,int* free,int* moved){
        int space=0;
        for(unsigned j=0;j<children;j++)space+=free[j];
        if(!budget||int(budget)==space){
            for(unsigned j=0;j<children;j++)moved[j]=budget?free[j]:0;
            return;
        }
        float low=-8.f,high=8.f,bottom=0.f,top=float(space);
        for(int step=0;step<12;step++){
            const float m=.5f*(low+high);
            float got=0;
            for(unsigned j=0;j<children;j++)
                got+=float(free[j])*std::clamp(score[j]+m,0.f,1.f);
            if(got<float(budget)){low=m;bottom=got;}
            else {high=m;top=got;}
        }
        const float intercept=low+(high-low)*((budget-bottom)/std::max(.0001f,top-bottom));
        int left=int(budget);
        float residual=.5f;
        for(unsigned j=0;j<children;j++){
            space-=free[j];
            float goal=float(free[j])*std::clamp(score[j]+intercept,0.f,1.f)+residual;
            int take=std::clamp(int(goal),std::max(0,left-space),std::min(free[j],left));
            moved[j]=take;
            left-=take;
            residual=goal-float(take);
        }
    }
    void grow(Mass parent,Index p,int span,uint32_t salt,float gain){
        for(unsigned j=0;j<species;j++)if(parent[j]==quantum){
            std::fill(pixels,pixels+children,parent.pack());return;
        }
        const Forcing field(p,span,salt);
        alignas(64) float sites[species][children];
        alignas(64) int room[children],taken[children];
        for(unsigned j=0;j<children;j++){
            const int x=j%8,y=j/8;
            auto f=field.at(x,y);
            Environment wind=climate(fieldSeed(p.x*8+x,p.y*8+y,salt^0x7d47b579u));
            // Exposed slopes shed water and reveal bedrock. Sheltered
            // concavities retain moisture, favouring roots and snowpack.
            float sun=f.exposure+.201f*wind.exposure;
            float wet=f.water+.166f*wind.water-.279f*sun;
            float mineral=f.stone+.151f*wind.stone-.357f*wet;
            sites[frost][j]=gain*(.419f*wet-.501f*sun-.188f*mineral);
            sites[stone][j]=gain*(.665f*mineral+.358f*sun);
            sites[tree][j]=gain*(.564f*wet-.423f*sun-.182f*mineral);
            sites[grass][j]=gain*(.539f*wet+.369f*sun-.209f*mineral);
            room[j]=quantum;
            pixels[j]=0;
        }
        for(const unsigned j:{frost,stone,tree,grass}){
            if(!parent[j])continue;
            settle(parent[j]*children,sites[j],room,taken);
            for(unsigned k=0;k<children;k++){
                pixels[k]|=uint32_t(taken[k])<<(8*(j-1));room[k]-=taken[k];
            }
        }
    }
};
} // namespace peri::cover
