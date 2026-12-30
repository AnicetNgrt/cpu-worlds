#pragma once
// Included by biomass.hpp in peri::geo.
#include "stature.hpp"
namespace succession {
// The canopy model lives in planetary material coordinates. Four dry
// matter pools occupy each site. Decomposition releases minerals into
// the soil. Every unit consumed by new wood comes out of that reserve.
// Seed dispersal and fire reach the six neighbouring stands each epoch.
// All exchanges use integer arithmetic shared with succession.mjs.
constexpr int size=32,cells=size*size*size,epochs=48;
inline uint32_t seed(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;
    return x^(x>>16);
}
struct Forest {
    alignas(64) uint32_t cover[cells],wood[cells];
    uint32_t transfers=0,burns=0,growth=0,dead=0;
    Forest(){
        using std::min;using std::max;
        auto field=[](){return std::vector<int>(cells,0);};
        auto rain=field(),heat=field(),temp=field();
        auto a=field(),b=field(),c=field(),litter=field(),fire=field();
        auto A=field(),B=field(),C=field(),L=field(),nextFire=field();
        std::vector<int> adjacent(6*cells);
        for(int p=0;p<cells;p++){
            int x=p&31,y=(p>>5)&31,z=p>>10;
            int *q=adjacent.data()+6*p;
            q[0]=p+(x==0?31:-1);q[1]=p+(x==31?-31:1);
            q[2]=p+(y==0?992:-32);q[3]=p+(y==31?-992:32);
            q[4]=p+(z==0?31744:-1024);q[5]=p+(z==31?-31744:1024);
            uint32_t v=seed(p+407921);
            rain[p]=int(v&255)-128;
            heat[p]=int((v>>8)&255)-128;
            a[p]=((v>>16)&15)+1;b[p]=((v>>20)&15)+1;c[p]=((v>>24)&15)+1;
            litter[p]=(v>>28)*2;
        }
        auto diffuse=[&](std::vector<int>& f){
            for(int i=0;i<5;i++){
                for(int p=0;p<cells;p++){
                    int s=6*f[p];
                    for(int j=6*p;j<6*p+6;j++)s+=f[adjacent[j]];
                    temp[p]=int(std::floor((s+6)/12.));
                }
                f.swap(temp);
            }
            for(int& value:f)value=std::clamp(128+4*value,0,255);
        };
        diffuse(rain);diffuse(heat);
        for(int year=0;year<epochs;year++){
            const int front=int(seed(year+60793)&127)-68;
            for(int p=0;p<cells;p++){
                int sp=0,sb=0,sc=0,ember=0;
                for(int j=6*p;j<6*p+6;j++){
                  const int i=adjacent[j];
                  sp+=a[i];sb+=b[i];sc+=c[i];ember+=fire[i];
                }
                const int old=a[p]+b[p]+c[p],soil=255-old-litter[p];
                const uint32_t v=seed(p+year*cells+991581);
                const int wet=min(255,max(0,rain[p]+front+(litter[p]>>1)-(old>>3)));
                const int hot=heat[p],light=255-old;
                const int spread=max(0,181-wet)*(old+litter[p]);
                const int burn=old>45&&(int(v&65535)<((spread*(9+ember*281))>>10));
                nextFire[p]=burn?1:0;
                const int drought=max(0,76-wet),cold=max(0,82-hot);
                const int dieP=min(a[p],(a[p]*(7+(drought>>2)+max(0,hot-169)+(burn?133:0))+(int(v>>16)&255))>>8);
                const int dieB=min(b[p],(b[p]*(5+(drought>>1)+(cold>>1)+(burn?202:0))+(int(v>>20)&255))>>8);
                const int dieC=min(c[p],(c[p]*(15+(old>>4)+(cold>>1)+(burn?94:0))+int(v>>24))>>8);
                const int loss=dieP+dieB+dieC;
                const int decay=min(litter[p],(litter[p]*(19+(wet>>3)+(hot>>4))+int(v&255))>>8);
                const int nextSoil=soil+decay;
                const int pine=max(4,224-hot+(wet>>2));
                const int broad=max(4,wet+(hot>>1)-41);
                const int pioneer=max(4,106+(hot>>2)+(light>>1)-(wet>>2));
                const int wp=(a[p]*22+sp+37)*pine;
                const int wb=(b[p]*25+sb+28)*broad;
                const int wc=(c[p]*19+sc+126)*pioneer;
                const int total=wp+wb+wc+1;
                const int available=burn?0:((nextSoil*(31+wet+(hot>>2)+(light>>2))+int(v&1023))>>10);
                const int gp=min(available,(available*wp+int(v&8191))/total);
                const int gb=min(available-gp,(available*wb+(int(v>>13)&8191))/total);
                const int gc=available-gp-gb;
                A[p]=a[p]-dieP+gp;B[p]=b[p]-dieB+gb;C[p]=c[p]-dieC+gc;
                L[p]=litter[p]+loss-decay;
                transfers+=decay;burns+=nextFire[p];growth+=available;dead+=loss;
            }
            a.swap(A);b.swap(B);c.swap(C);litter.swap(L);fire.swap(nextFire);
        }
        for(int p=0;p<cells;p++)
            cover[p]=a[p]|(b[p]<<8)|(c[p]<<16)|(uint32_t(litter[p])<<24);
        for(int p=0;p<cells;p++)wood[p]=a[p]+b[p]+c[p];
    }
};
inline const Forest& atlas(){static const Forest sites;return sites;}

// Long-lived roost corridors. Existing generations are conserved to 126 m
// and blend into the surrounding community over the next 86 m.
inline constexpr double brood[4][3]={
    {-4604363.8,-303106.12,8871750.71},
    {-4604296.96,-303512.48,8871771.51},
    {-5565389.3,4711067.58,6843411.73},
    {-5397127.78,5817546.84,6084994.7}
};
inline double ramp(double x){
    x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
}
inline double blend(double a,double b,double t){return a+(b-a)*t;}
struct Site {
    double amount,wild,mature,pine,broad,pioneer,soil,litter,dry;
    double grant=0.;
};
inline Site settle(double x,double y,double z,double opening,const alluvial::Site<double>* bank=nullptr,ecology::Pools<double>* local=nullptr){
    double wild=1;
    for(const auto& site:brood){
        double dx=x-site[0];
        if(std::abs(dx)>212)continue;
        double dy=y-site[1],dz=z-site[2];
        wild=std::min(wild,ramp((std::sqrt(dx*dx+dy*dy+dz*dz)-126.)/86.));
    }
    if(biosphere::ready()){
        auto g=ecology::region(x,y,z);
        if(bank)alluvial::assemble(g,*bank);
        if(local)*local=g;
        double pine=g.conifer*243.;
        double broad=g.deciduous*244.+g.humid*127.;
        double pioneer=g.savanna*276.+g.humid*95.;
        double moisture=ecology::reserve(g);
        double timber=g.tree();
        double growth=ecology::canopy(g,opening);
        double mature=ramp((timber-.117)/.615);
        double dry=ecology::drought(g);
        double litter=std::clamp((g.shrubs()+.311*timber)*255.,0.,255.);
        return {blend(opening,growth,wild),wild,mature,pine,broad,pioneer,moisture,litter,dry,bank?bank->available:0.};
    }
    lithosphere::Query p(x,y,z);
    auto* soilWater=lithosphere::atlas().soil+p.cell();
    constexpr int width=lithosphere::width;
    double soil=blend(blend(soilWater[0],soilWater[1],p.x),
                      blend(soilWater[width],soilWater[width+1],p.x),p.y)/255.;
    double a=x/128.,b=y/128.,c=z/128.;
    int X=int(std::floor(a)),Y=int(std::floor(b)),Z=int(std::floor(c));
    double u=ramp(a-X),v=ramp(b-Y),w=ramp(c-Z);
    auto* cover=atlas().cover;
    auto get=[&](int i,int j,int k){return cover[(i&31)+32*(j&31)+1024*(k&31)];};
    auto field=[&](int shift){
        auto row=[&](int j,int k){
            return blend((get(X,j,k)>>shift)&255,(get(X+1,j,k)>>shift)&255,u);
        };
        return blend(blend(row(Y,Z),row(Y+1,Z),v),blend(row(Y,Z+1),row(Y+1,Z+1),v),w);
    };
    double pine=field(0),broad=field(8),pioneer=field(16),litter=field(24);
    double timber=pine+broad+pioneer;
    double mature=ramp((timber-122.)/91.);
    double x0=x*1.e-7,y0=y*1.e-7,z0=z*1.e-7;
    double belt=std::abs(y0+.074*x0-.053*z0+.147*x0*z0+.068*y0*(x0*x0-z0*z0));
    double dry=ramp((.241-std::abs(belt-.456))/.188)*ramp((.988-soil)/.437);
    double roots=std::clamp(.24*opening+.816*ramp((.687*opening+.653*mature+.476*soil-.502)/.82),0.,1.);
    double amount=blend(opening,roots*(1.-.872*dry),wild);
    return {amount,wild,mature,pine,broad,pioneer,soil,litter,dry};
}
struct Phenotype { float type,stature,span,stout; double survival; };
inline Phenotype grow(const Site& site,double latitude,double height,float roll,float age){
    double alpine=ramp((height-8110.)/1580.+.78*std::abs(latitude)-.19);
    double humidity=site.soil;
    double pine=(18.+site.pine)*(.64+2.7*alpine);
    double broad=(26.+site.broad)*(1.36-.89*alpine);
    double fan=(16.+site.pioneer)*(.96+.29*humidity);
    double total=pine+broad+fan;
    double l=blend(.266,pine/total,site.wild),h=blend(.81,1.-fan/total,site.wild);
    float type=site.wild==0.?roll:roll<l?.11f:roll>h?.93f:.54f;
    double vigor=std::clamp(.683*site.mature+.33*humidity-.177*alpine-.435*site.dry,0.,1.);
    auto shape=timber::habit(humidity,site.dry,site.mature,alpine,site.wild);
    if(site.grant>0.)shape.width=alluvial::occupiedWidth(shape.width,site.grant);
    double length=shape.height(age);
    double stature=blend(1.,.83+.524*vigor+.481*vigor*age*age*age,site.wild);
    return {type,float(stature*length),float(shape.width/length),float(shape.stout),shape.survival()};
}

// Resolve the same translated volume at distant ray hits. Transmittance
// falls back to the population mean as one pixel spans several stands.
inline F read(I i,const uint32_t* field){
#ifdef __AVX512F__
    return toF(_mm512_i32gather_epi32(i,field,4));
#else
    return toF(_mm512_i32gather_epi32(reinterpret_cast<const int*>(field),i,4));
#endif
}
inline F amount(const Frame& f,V dp,F opening){
    V n=V(f.up)+dp*(1.f/f.r);
    if(biosphere::ready()){
        auto g=ecology::Stencil(n).fetch<false>();if(isles::on())isles::settle(n,g);
        F cover=ecology::canopy(g,opening);
        F wild=1;
        for(const auto& site:brood){
            Vec delta{float(f.crust.xyz[0]-site[0]),float(f.crust.xyz[1]-site[1]),float(f.crust.xyz[2]-site[2])};
            if(!any(absF(delta.x+dp.x)<212.f))continue;
            wild=lo(wild,smooth(126.f,212.f,len(V(delta)+dp)));
        }
        return mix(opening,cover,wild);
    }
    F scale=1.f/hi(.001f,absF(n.x)+absF(n.y)+absF(n.z));
    F fold=hi(0.f,-n.y);
    F u=(1.f+(n.x+sel(n.x<0.f,-fold,fold))*scale)*176.f+.5f;
    F v=(1.f+(n.z+sel(n.z<0.f,-fold,fold))*scale)*176.f+.5f;
    F i=lo(352.f,hi(0.f,floorF(u))),j=lo(352.f,hi(0.f,floorF(v)));
    I q=toI(i+354.f*j);
    const auto* water=lithosphere::atlas().soil;
    F soil=mix(mix(read(q,water),read(q,water+1),u-i),
               mix(read(q,water+354),read(q,water+355),u-i),v-j)*(1.f/255.f);
    V a=V(f.crust.parcel)+dp*(1.f/128.f);
    F x=floorF(a.x),y=floorF(a.y),z=floorF(a.z);
    F X=ease(a.x-x),Y=ease(a.y-y),Z=ease(a.z-z);
    I x0=toI(x)&ivec(31),y0=toI(y)&ivec(31),z0=toI(z)&ivec(31);
    I x1=addi(x0,ivec(1))&ivec(31),y1=addi(y0,ivec(1))&ivec(31),z1=addi(z0,ivec(1))&ivec(31);
    auto* wood=atlas().wood;
    auto row=[&](I j,I k){
        I p=addi(muli(j,32),muli(k,1024));
        return mix(read(addi(p,x0),wood),read(addi(p,x1),wood),X);
    };
    F timber=mix(mix(row(y0,z0),row(y1,z0),Y),mix(row(y0,z1),row(y1,z1),Y),Z);
    F mature=smooth(122.f,213.f,timber);
    F cover=sat(.24f*opening+.816f*smooth(.502f,1.322f,.687f*opening+.653f*mature+.476f*soil));
    // The dry belt follows the same convergence latitude as rainfall.hpp.
    F belt=absF(n.y+.074f*n.x-.053f*n.z+.147f*n.x*n.z+.068f*n.y*(sq(n.x)-sq(n.z)));
    F dry=smooth(.241f,.053f,absF(belt-.456f))*smooth(.988f,.551f,soil);
    cover=cover*(1.f-.872f*dry);
    F wild=1;
    for(const auto& site:brood){
        Vec delta{float(f.crust.xyz[0]-site[0]),float(f.crust.xyz[1]-site[1]),float(f.crust.xyz[2]-site[2])};
        if(!any(absF(delta.x+dp.x)<212.f))continue;
        V offset=V(delta)+dp;
        wild=lo(wild,smooth(126.f,212.f,len(offset)));
    }
    return mix(opening,cover,wild);
}
} // namespace succession
