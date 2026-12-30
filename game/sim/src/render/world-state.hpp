#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
// Two independent solvers. A volume has one ghost longitude column for
// spatial interpolation. Units are km, seconds, and packed optical properties.
namespace atmosphere {
struct Shape {
    int w,h,d,offset;
    float z0,z1;
    constexpr int stride() const { return w+1; }
    constexpr int plane() const { return stride()*h; }
    constexpr int size() const { return plane()*d; }
};
constexpr Shape globe{256,128,26,0,-130.f,230.f};
constexpr Shape eye{192,128,40,globe.size(),-130.f,230.f};
// The active tracer sheet is a separate set of advected properties in
// the rotating equatorial frame. A sidecar may still deliver a CLV4 grid
// without it while the simulation pool is being upgraded.
constexpr Shape plume{2048,1024,1,globe.size()+eye.size(),0,1};
constexpr int extended=plume.offset+plume.size();
// A compact, sparse set of 3D impulse responses follows the weather.
// Each 64-byte header is followed by 24^3, 12^3 and 6^3 source cells
// and a guard word for the vectorized byte gathers in the last row.
constexpr int sparkGroups=8,sparkLanes=4,sparks=sparkGroups*sparkLanes;
constexpr int glowCells=24*24*24+12*12*12+6*6*6;
// A leader is a tree in the same local coordinates as its scattering
// estimate. Quantization is 3.815 m, well below a typical beam radius.
constexpr int channels=96;
struct Fork {
    int16_t x,y,z;
    uint8_t parent,current;
};
static_assert(sizeof(Fork)==8);
// The same fine-scale tortuosity is evaluated in the renderer and when
// particles leave a channel. Endpoints remain fixed at each subdivision.
constexpr int splinters=16;
struct Conductor {
    struct Point {float x,y,z;};
    Point p[splinters+1];
    static Point local(Fork f){
        return {f.x/262144.f,f.y/262144.f,f.z/262144.f};
    }
    inline void subdivide(Fork a,Fork b){
        p[0]=local(a);p[splinters]=local(b);
        uint32_t seed=(uint32_t(a.x)*811731u+uint32_t(a.y)*7319381u+uint32_t(a.z)*11290591u)|1u;
        auto jitter=[&](){
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            return (int32_t(seed)/2147483648.f);
        };
        auto sq=[](float x){return x*x;};
        const Point c=p[0],d=p[splinters];
        float r=.106f*std::sqrt(sq(c.x-d.x)+sq(c.y-d.y)+sq(c.z-d.z));
        for(int s=splinters/2;s;s/=2){
            for(int i=s;i<splinters;i+=s*2){
                const Point x=p[i-s],y=p[i+s];
                p[i]={.5f*(x.x+y.x)+r*jitter(),.5f*(x.y+y.y)+r*jitter(),.5f*(x.z+y.z)+r*jitter()};
            }
            r*=.51f;
        }
    }
};
constexpr int channelStart=16+glowCells/4+1;
constexpr int glowWords=channelStart+channels*2;
constexpr int radiant=extended+sparks*glowWords;
// Optional rotating flow. A single tick precedes three planes of two
// inverse displacements each. Keep all older optics and lightning offsets.
constexpr Shape flow{512,256,3,radiant+1,0,1};
constexpr int transported=flow.offset+flow.size();
// A through-storm section in the local grid, sampled along the approach.
// Six planes of packed measurements follow the material maps. Each
// longitude row retains the conventional clamped guard column.
constexpr Shape curtain{192,40,6,transported,-130.f,230.f};
constexpr int precipitating=curtain.offset+curtain.size();
// Optional gas deformation, follow the trigger section without moving it.
// Lower halves are a three-vector in 256 m steps. Upper halves hold the
// difference of upper and lower column winds in units of 1/64 m/s.
constexpr Shape gyre{512,256,3,precipitating,0,1};
constexpr int circulating=gyre.offset+gyre.size();
struct Flash {
    float x,y,z,power;            // planet-relative world units
    float width,charge,height,liquid;
    float escape,absorb,limit,interactions;
    float flux,up,origin,delay;
};
static_assert(sizeof(Flash)==64);
constexpr Shape sea{160,80,18,0,4.f,34.f};
constexpr Shape basalt{160,80,18,sea.size(),5.f,48.f};
constexpr Shape polar{160,80,18,sea.size()*2,4.f,34.f};
constexpr int words(int channel){return channel?globe.size()+eye.size():3*sea.size();}
// Optional channel zero adds one periodic lower-air sheet per body.
// They follow the optical data so all original offsets remain valid.
constexpr int gusted=words(0)+3*sea.plane();
// Optional Glacia cell-centred subgrid. Each row has a duplicate
// longitude column. Layer 0 carries T, snow, stress, pore pressure.
// Layer 1 carries water flux, saltation, suspended ice and aperture.
constexpr Shape cryo{320,160,2,gusted,0,1};
constexpr int frozen=cryo.offset+cryo.size();
// Optional Pelagos spectral wave moments. Same wrap and latitude
// convention as the frozen layer. All earlier word offsets are fixed.
constexpr Shape swell{320,160,1,frozen,0,1};
constexpr int swells=swell.offset+swell.size();
// Vesper's optional volcanic reservoir and aerosol transport sheet.
// Plane zero stores pressure, gate, mass flux and melt temperature.
// Plane one stores surface heat, ash, secondary haze and fallout.
constexpr Shape basaltFlow{320,160,2,swells,0,1};
constexpr int molten=basaltFlow.offset+basaltFlow.size();
// Six magnetic rings on Glacia, three in each hemisphere. The
// geometry, emission and precipitating electron planes are periodic.
constexpr Shape oval{2048,6,3,molten,0,1};
constexpr int boreal=oval.offset+oval.size();
// Optional Pelagos mixed-phase state. A solver step is followed by
// three water profiles, then three pairs of inverse displacements along
// each Cartesian axis. All earlier optical offsets are independent.
constexpr Shape mixed{160,80,12,boreal+1,0,1};
constexpr int maritime=mixed.offset+mixed.size();
constexpr int windPlane(int id){return words(0)+(id==0?0:id==3?1:2)*sea.plane();}
constexpr bool compatible(int channel,int n){
    return n==words(channel)*4||(channel==0&&(n==gusted*4||n==frozen*4||n==swells*4||n==molten*4||n==boreal*4||n==maritime*4))||(channel==1&&(n==extended*4||n==radiant*4||n==transported*4||n==precipitating*4||n==circulating*4));
}
inline bool readVolume(FILE* file,int channel,std::vector<uint32_t>& target){
    if(std::fseek(file,0,SEEK_END)!=0)return false;
    long count=std::ftell(file);
    if(count<=0||count>circulating*4||!compatible(channel,int(count)))return false;
    if(std::fseek(file,0,SEEK_SET)!=0)return false;
    target.resize(count/4);
    return std::fread(target.data(),4,target.size(),file)==target.size()&&std::fgetc(file)==EOF;
}
constexpr uint32_t magic=0x34564c43; // CLV4
constexpr int update=104,commit=105,cached=106;
constexpr int block=64*1024;
struct Field {
    std::vector<uint32_t> past,current,staging;
    uint32_t active=0,staged=0;
    int bytes=0;
    float start=0,inverse=0;
    bool valid()const{return active!=0;}
    bool hasPlumes()const{return current.size()>=extended;}
    bool hasFlashes()const{return current.size()>=radiant;}
    bool hasFlow()const{return current.size()>=transported;}
    bool hasDecks()const{return current.size()>=precipitating;}
    bool hasGyres()const{return current.size()>=circulating;}
    // Keep the low bits supplied in a split camera timestamp through
    // subtraction. The relative weight fits a float even late in a run.
    float preciseFraction(double t)const{
        if(past.empty())return 1;
        return float(std::clamp((t-start)*inverse,0.,1.));
    }
    float fraction(float t)const{
        if(past.empty())return 1;
        return std::clamp((t-start)*inverse,0.f,1.f);
    }
    void* receive(int channel,uint32_t version,int offset,int size){
        int total=(channel?circulating:maritime)*4;
        if(!version||offset<0||size<=0||size>block||offset>total-size)return nullptr;
        if(!offset){
            staging.resize(total/4);
            staged=version;
            bytes=0;
        }
        if(staged!=version||offset!=bytes)return nullptr;
        bytes+=size;
        return reinterpret_cast<uint8_t*>(staging.data())+offset;
    }
    using Reader=bool(*)(std::FILE*,int,uint32_t,std::vector<uint32_t>&);
    bool load(int channel,uint32_t version,float time,float duration,bool reset,Reader reader=nullptr){
        char path[80];
        std::snprintf(path,sizeof(path),"aircache/air-%d-%u.bin",channel,version);
        std::FILE* source=std::fopen(path,"rb");
        if(!source)return false;
        bool ok=(reader&&reader(source,channel,version,staging))||readVolume(source,channel,staging);
        std::fclose(source);
        if(!ok)return false;
        staged=version;
        bytes=4*int(staging.size());
        if(reset){current.clear();past.clear();}
        return activate(channel,version,time,duration);
    }
    bool activate(int channel,uint32_t version,float time,float duration){
        if(!version||version!=staged||!compatible(channel,bytes)||!(duration>=0&&duration<=90))return false;
        staging.resize(bytes/4);
        // Only called by the single command reader with OpenMP jobs drained.
        // Old buffers are retained for genuinely continuous interpolation.
        past.swap(current);
        current.swap(staging);
        if(past.size()!=current.size()){
            if((!channel||std::min(past.size(),current.size())>=precipitating)&&!past.empty()){
                // A rolling upgrade may change the optional sheet without
                // invalidating the interpolated cloud volume.
                size_t first=past.size();
                past.resize(current.size());
                if(first<current.size())std::copy(current.begin()+first,current.end(),past.begin()+first);
            }else past.clear();
        }
        active=version;
        staged=0;bytes=0;
        start=time;
        inverse=1.f/std::max(.01f,duration);
        return true;
    }
};
inline Field fields[2];
}
