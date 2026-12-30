// Co-orbital dense ice. Run once per shared world. The simulator never
// reads a camera, nor does it request data from any render job.
#include "near-gravity.hpp"
#include <random>
#include <chrono>
#include <cstdio>
#include <thread>
#include <cstdlib>
#include <stdexcept>
#include <limits>
#include <omp.h>
namespace braid {
struct State {
    double seconds;
    uint64_t collisions;
    uint32_t version,source;
    Body p[count];
};
struct Sheet {
    State s{};
    LocalGravity contactsGravity;
    Mesh<> mesh;
    Contacts contacts;
    Contact last{};
    Force f[count];
    double omega=1,epsilon=-1,duration=dt,maxOverlap=0;
    int passes=2;
    void reset(uint32_t seed=13579){
        s={};s.version=magic;s.source=(seed&0x0fffffffu)|(uint32_t(sizes.index)<<28);
        std::mt19937 rng(seed);
        auto choose=[&](){return double(rng())*(1./4294967296.);};
        auto normal=[&](){return std::sqrt(-2*std::log(1-choose()))*std::cos(2*pi*choose());};
        static_assert(128*256==count);
        for(int i=0;i<128;i++)for(int j=0;j<256;j++){
            auto& a=s.p[256*i+j];
            a={(i+.5)*(lx/128)-.5*lx+.36*(choose()-.5),
               (j+.5)*(ly/256)-.5*ly+.47*(choose()-.5),
               ((i+j)&1?1.:-1.)*(1.39+1.23*choose()),
               normal()*.00172,normal()*.00086,normal()*.00061};
        }
        // Relax the mixed-size initial packing before starting the clock.
        if(sizes.index){
            Contact initial{};
            contacts.collide(s.p,0,initial,0,24);
        }
        // Centre of mass follows the reference circular orbit.
        Body mean{};
        for(const auto& a:s.p){
            double w=sizes.weight[&a-s.p]/count;
            mean.x+=a.x*w;mean.y+=a.y*w;mean.z+=a.z*w;
            mean.u+=a.u*w;mean.v+=a.v*w;mean.w+=a.w*w;
        }
        for(auto& a:s.p){
            a.x-=mean.x;a.y-=mean.y;a.z-=mean.z;
            a.u-=mean.u;a.v-=mean.v;a.w-=mean.w;
            normalize(a,0);
        }
        gravity();
    }
    void gravity(){
        std::fill_n(f,count,Force{});
        if(omega==0)return;
        double shift=slide(s.seconds);
        mesh.solve(s.p,f,shift);
        contactsGravity.apply(s.p,f,shift);
    }
    void kick(double length){
        double q=length*omega;
        for(int i=0;i<count;i++){
            s.p[i].u+=f[i].x*q;
            s.p[i].v+=f[i].y*q;
            s.p[i].w+=f[i].z*q;
        }
    }
    void step(){
        kick(duration*.5);
        s.seconds+=duration;
        double shift=slide(s.seconds);
        for(auto& a:s.p){drift(a,duration);normalize(a,shift);}
        last={};
        contacts.collide(s.p,shift,last,epsilon,passes);
        maxOverlap=std::max(maxOverlap,last.penetration);
        s.collisions+=last.hits;
        gravity();
        kick(duration*.5);
    }
    static uint64_t digest(const State& raw){
        const auto* src=reinterpret_cast<const uint8_t*>(&raw);
        uint64_t a=14695981039346656037ull;
        for(size_t i=0;i<sizeof(raw);i++)a=(a^src[i])*1099511628211ull;
        return a;
    }
    bool restore(const char* file){
        FILE* p=std::fopen(file,"rb");
        if(!p)return false;
        uint64_t hash=0;
        bool ok=std::fread(&s,sizeof(s),1,p)==1&&std::fread(&hash,8,1,p)==1&&
            std::fgetc(p)==EOF&&s.version==magic&&digest(s)==hash&&spectrum(s.source)==sizes.index;
        std::fclose(p);
        if(!ok||!(s.seconds>=0&&s.seconds/dt<UINT32_MAX))return false;
        for(const auto& a:s.p){
            if(!(std::abs(a.x)<=lx/2&&std::abs(a.y)<=ly/2&&std::abs(a.z)<64&&
                 std::abs(a.u)<1&&std::abs(a.v)<1&&std::abs(a.w)<1))return false;
        }
        gravity();
        return true;
    }
    void save(const char* file){
        uint64_t hash=digest(s);
        FILE* p=std::fopen("braid.tmp","wb");
        if(!p||std::fwrite(&s,sizeof(s),1,p)!=1||std::fwrite(&hash,8,1,p)!=1||
           std::fclose(p)!=0||std::rename("braid.tmp",file)!=0)
            throw std::runtime_error("Writing ice state failed");
    }
    void sample(Packet& a)const{
        auto& h=a.header;
        h={};h.tag=magic;h.n=count;h.bytes=sizeof(a);h.epoch=uint32_t(std::llround(s.seconds/dt));
        h.seconds=s.seconds;h.collisions=s.collisions;h.shift=float(slide(s.seconds));
        h.rate=speed;h.depth=optical;h.density=sigma;
        h.hits=last.hits;h.dissipation=float(last.lost);
        h.peakImpact=float(last.peak);h.timeStep=duration;h.trajectory=s.source|(sizes.index?highFlight:0u);
        double height=0,vel=0,up=0,px=0,py=0,pz=0;
        constexpr int nx=32,ny=42;
        int intensity[nx*ny]={};
        for(int i=0;i<count;i++){
            const auto& b=s.p[i];
            if(!(std::abs(b.z)<31.999*heightScale(h.trajectory)&&std::abs(b.x)<=lx/2&&std::abs(b.y)<=ly/2&&
                b.u*b.u+b.v*b.v+b.w*b.w<.04))throw std::runtime_error("Unbound particle");
            double w=sizes.weight[i];
            height+=b.z*b.z*w;vel+=b.u*b.u*w;up+=b.w*b.w*w;px+=b.u*w;py+=b.v*w;pz+=b.w*w;
            auto& p=a.p[i];
            p.x=uint16_t(std::clamp(std::lround((b.x/lx+.5)*65536),0l,65535l));
            p.y=uint16_t(std::clamp(std::lround((b.y/ly+.5)*65536),0l,65535l));
            p.z=int16_t(std::lround(b.z*(1024/heightScale(h.trajectory))));
            intensity[(int(p.x)*nx>>16)*ny+(int(p.y)*ny>>16)]++;
        }
        double mean=double(count)/(nx*ny),var=0;
        for(int v:intensity)var+=(v-mean)*(v-mean);
        h.contrast=float(std::sqrt(var/(nx*ny))/mean);
        h.rmsHeight=float(std::sqrt(height/count));
        h.radialDispersion=float(std::sqrt(vel/count));
        h.verticalDispersion=float(std::sqrt(up/count));
        h.stability=float(std::sqrt(vel/count)*freq/(3.36*G*sigma));
        h.momentum=float(std::sqrt(px*px+py*py+pz*pz)/count);
    }
};
}
#ifndef BRAID_LIBRARY
using namespace braid;
int main(int argc,char** argv){
    using clock=std::chrono::steady_clock;
    const bool live=argc==1;
    const int steps=live?0:std::atoi(argv[1]);
    const int emit=argc>2?std::atoi(argv[2]):1;
    static Sheet model;
    static Packet frame;
    if(argc>3)model.duration=std::atof(argv[3]);
    if(argc>4)model.omega=std::atof(argv[4]);
    if(argc>5)model.epsilon=std::atof(argv[5]);
    if(argc>6)model.passes=std::atoi(argv[6]);
    if(!live&&(steps<1||emit<1||model.duration<=0||model.duration>160||
            model.passes<1||model.passes>12))return 2;
    if(std::abs(freq*freq-gm/(ring*ring*ring))>1.e-20)return 3;
    if(!std::getenv("OMP_NUM_THREADS"))omp_set_num_threads(2);
    sizes.set(std::getenv("BRAID_SPEC")?std::atoi(std::getenv("BRAID_SPEC")):2);
    if(live){
        if(!model.restore("braid-live.bin")&&!model.restore("braid-seed.bin"))return 4;
    }else if(argc>7){
        if(!model.restore(argv[7]))return 5;
    }else model.reset();
    auto start=clock::now(),due=start;
    uint64_t hits=model.s.collisions;
    for(int64_t i=1;live||i<=steps;i++){
        model.step();
        if(i%emit==0||(!live&&i==steps)){
            model.sample(frame);
            if(std::fwrite(&frame,sizeof(frame),1,stdout)!=1||std::fflush(stdout)!=0)return 6;
        }
        if(live){
            if(i%48==0)model.save("braid-live.bin");
            due+=std::chrono::milliseconds(500);
            auto now=clock::now();
            if(due<now-std::chrono::milliseconds(700))due=now;
            std::this_thread::sleep_until(due);
        }
    }
    double elapsed=std::chrono::duration<double>(clock::now()-start).count();
    auto& h=frame.header;
    std::fprintf(stderr,"%.4f ms/step %llu hits peak overlap %.6g Q %.4f contrast %.4f rms-z %.4f orbit %.3f\n",
        1000*elapsed/steps,(unsigned long long)(model.s.collisions-hits),model.maxOverlap,
        h.stability,h.contrast,h.rmsHeight,h.seconds*freq/(2*pi));
    model.save("braid-offline.bin");
}
#endif
