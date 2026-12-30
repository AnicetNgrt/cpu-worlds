// Sparse electroluminescence in the giant's convective layers. These are
// diagnostic fields derived from the evolving state. They never feed energy
// back into the thermal equations or perturb a restart's numerical history.
namespace lightning {
using atmosphere::Flash;
struct Source {
    int index=0,grid=0;
    float merit=0;
    Vec center{};
};
struct Dice {
    uint32_t seed;
    float draw(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return (.5f+float(seed>>9))*(1.f/8388608.f);
    }
    Vec isotropic(){
        const float q=2.f*draw()-1.f,r=sqrtf(max(0.f,1.f-q*q)),a=2.f*pi*draw();
        return {r*cosf(a),r*sinf(a),q};
    }
    Vec bend(Vec d){
        // Henyey-Greenstein phase. The wide lobe also approximates the
        // unresolved component of small forward scattering events.
        constexpr float g=.58f;
        const float u=draw();
        float mu=(1+g*g-sq((1-g*g)/(1-g+2*g*u)))/(2*g);
        float a=2*pi*draw(),r=sqrtf(max(0.f,1-mu*mu));
        Vec v=unit(cross(d,std::abs(d.z)<.87f?Vec{0,0,1}:Vec{1,0,0}));
        return d*mu+v*(r*cosf(a))+cross(d,v)*(r*sinf(a));
    }
};
// Each zone competes on charge, updraft, suspended condensate and
// overlying cloud. Weighted reservoir sampling prevents the numerically
// strongest updraft from capturing every discharge in every epoch.
inline void sources(const Grid& g,Source* bank){
    const int plane=g.s.plane();
    const int seed=int(g.steps/8);
    for(int j=2;j<g.s.h-2;++j)for(int i=1;i<g.s.w-1;++i){
        const int xy=g.cell(i,j);
        const Site& loc=g.grid[xy];
        const float dist=sqrtf(sq(dot(loc.normal,sx)*(16000/1820.f))+sq(dot(loc.normal,sy)*(16000/1090.f)));
        if(g.patch&&dist>1.91f)continue;
        if(!g.patch&&dist<2.1f&&dot(loc.normal,center)>0)continue;
        int stream=!g.patch?3:dist<.62f?0:2;
        float column=0;
        for(int k=g.s.d-2;k>0;--k){
            const int z=xy+plane*k;
            const Cell& c=g.state[z];
            float extent=column+.5f*c.c*g.dz;
            column+=c.c*g.dz;
            const float altitude=g.s.z0+k*g.dz;
            if(altitude< -37.f||extent>92)break;
            if(c.c<.095f||c.e<.022f||c.w<.04f)continue;
            const float positive=(.3f+min(1.7f,c.w))*sq(c.e+.025f)*(.3f+c.c);
            const float lift=positive/(1+.065f*extent+sq(extent*.052f));
            const float trigger=clamp(.5f+.5f*hash(i,j,k,seed+9391),.0000001f,.9999999f);
            const int slot=int(8*clamp(.5f+.5f*hash(i,j,k,seed+27412),0,.999999f));
            int lane=stream;
            if(stream==0)lane=hash(i,j,0,seed+64)<0?0:1;
            const float merit=lift/(-logf(trigger));
            Source& b=bank[slot*4+lane];
            if(merit>b.merit)b={z,int(g.patch),merit,loc.normal*(g.R+altitude)};
        }
    }
}
constexpr int side=24,plane=side*side,N=side*plane;
constexpr float pitch=8.75f; // km
constexpr float major=.104f;
constexpr float albedo=.935f;
#ifndef PERI_SPARK_PHOTONS
#define PERI_SPARK_PHOTONS 49152
#endif
#include "leader.hpp"
struct Cloud {
    float sigma[N];
    float bulk[N];
    float scratch[N];
    // Center at cell 11.5 in the local, axis-aligned cube.
    float extinction(const Grid& g,Vec p){
        float r=sqrtf(dot(p,p));
        Vec n=p*(1.f/r);
        float x,y;
        if(g.patch){
            x=(.5f+dot(n,sx)*(8000/3800.f))*(g.s.w-1);
            y=(.5f+dot(n,sy)*(8000/2700.f))*(g.s.h-1);
        }else{
            x=(.5f+atan2f(n.x,n.z)*(.5f/pi))*g.s.w;
            y=(.5f+asinf(clamp(n.y,-1,1))/pi)*(g.s.h-1);
        }
        const float h=r-g.R;
        const auto c=g.interpolate(g.state,x,y,(h-g.s.z0)/g.dz,mix);
        return clamp(.0016f+.089f*c.c+.011f*sat((-7-h)/33.f),0,major);
    }
    static inline int key(int x,int y,int z){return x+y*side+z*plane;}
    static inline int cell(Vec p){
        if(p.x<0||p.y<0||p.z<0||p.x>=side||p.y>=side||p.z>=side)return -1;
        return key(int(p.x),int(p.y),int(p.z));
    }
    void smooth(int rounds){
        for(int n=0;n<rounds;n++)for(int d:{1,side,plane}){
            for(int i=0;i<N;i++){
                int x=(i/d)%side;
                scratch[i]=bulk[i]*.5f+(x?bulk[i-d]:0.f)*.25f+(x+1<side?bulk[i+d]:0.f)*.25f;
            }
            std::memcpy(bulk,scratch,sizeof(bulk));
        }
    }
    // Shoot paths from the branched ionized channel. Delta tracking uses a
    // fixed global majorant and piecewise-constant extinction per voxel.
    // Energy accounting includes escapes, absorption, and truncated paths.
    void transport(const Source& event,const Grid& g,uint32_t* target,int slot){
        const Vec middle={12.f,12.f,12.f};
        Dice rng{(uint32_t(g.steps+1)*131731u+uint32_t(event.index)*91591u+slot*3119u)|1u};
        const auto& c=g.state[event.index];
        const Vec p=event.center,normal=unit(p);
        for(int z=0;z<side;z++)for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            const int k=key(x,y,z);
            sigma[k]=extinction(g,p+Vec{x-11.5f,y-11.5f,z-11.5f}*pitch);
            bulk[k]=0;
        }
        Breakdown leader;
        leader.grow(normal,rng,sigma,target+atmosphere::channelStart);
#ifdef PERI_SPARK_INDEPENDENT
        // Independent, matched reference stream in offline convergence tests.
        rng.seed=(rng.seed^0xad12e571u)|1u;
#endif
        constexpr int rays=PERI_SPARK_PHOTONS;
        unsigned hit=0,beyond=0,absorbed=0,escape=0;
        for(int j=0;j<rays;j++){
            Vec q=middle+leader.point(rng);
            Vec d=rng.isotropic();
            int k=0;
            for(;k<64;++k){
                float flight=-logf(rng.draw())*(1.f/(pitch*major));
                q=q+d*flight;
                const int ix=cell(q);
                if(ix<0){++escape;break;}
                if(rng.draw()*major>sigma[ix])continue;
                hit++;
                if(rng.draw()>albedo){++absorbed;break;}
                bulk[ix]+=1;
                d=rng.bend(d);
            }
            if(k==64)++beyond;
        }
        assert(escape+absorbed+beyond==rays);
        smooth(2);
        float power=clamp(.5f+1.6f*c.e+.109f*c.w,.38f,1.21f);
        const float unitFlux=27.f/rays;
        float flux=0;
        for(int i=0;i<N;i++){
            const int x=i%side,y=(i/side)%side,z=i/plane;
            const float edge=min({x,y,z,side-1-x,side-1-y,side-1-z});
            // Medium source term per kilometer. Soft saturation very near
            // the subgrid source keeps a fly-through within display range.
            float q=bulk[i]*unitFlux*sat(edge/3.15f);
            bulk[i]=q/(.193f+q);
            flux+=bulk[i];
        }
        const float inv=1.f/rays;
        const Flash f{p.x*.001f,p.y*.001f,p.z*.001f,power,pitch*.001f,c.e,sqrtf(dot(p,p))-g.R,c.c,
            escape*inv,absorbed*inv,beyond*inv,hit*inv,flux,c.w,float(event.grid),.5f+.5f*hash(event.index,slot,0,int(g.steps))};
        std::memcpy(target,&f,sizeof(f));
        auto bytes=reinterpret_cast<unsigned char*>(target+16);
        // Mip levels store averages in linear radiometric units before
        // applying sqrt encoding. All work is done once per weather epoch.
        int n=side;
        for(;;){
            for(int j=0;j<n*n*n;j++)*bytes++=uint8_t(sqrtf(clamp(bulk[j]))*255.f+.5f);
            if(n==6)break;
            int k=0;
            for(int z=0;z<n;z+=2)for(int y=0;y<n;y+=2)for(int x=0;x<n;x+=2){
                int j=z*n*n+y*n+x;
                auto row=[&](int i){return (bulk[i]+bulk[i+1])+(bulk[i+n]+bulk[i+n+1]);};
                scratch[k++]=(row(j)+row(j+n*n))*.125f;
            }
            std::memcpy(bulk,scratch,k*sizeof(float));
            n>>=1;
        }
        assert(bytes==reinterpret_cast<unsigned char*>(target+atmosphere::channelStart-1));
    }
};
}
inline void discharge(World& grids,vector<uint32_t>& out){
    using namespace lightning;
    using namespace atmosphere;
    assert(out.size()>=radiant&&grids.size()==2);
    Source bank[sparks]{};
    sources(*grids[0],bank);
    sources(*grids[1],bank);
    std::fill(out.begin()+extended,out.begin()+radiant,0);
    // Each event owns one independent path stream. Changing the number of
    // solver threads has no effect on a single accumulation or stored byte.
    #pragma omp parallel for schedule(dynamic,1)
    for(int slot=0;slot<sparks;++slot){
        if(bank[slot].merit<=0)continue;
        Cloud chunk;
        chunk.transport(bank[slot],*grids[bank[slot].grid],out.data()+extended+slot*glowWords,slot);
    }
}
