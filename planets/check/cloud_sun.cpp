// Build the same uniform atmospheric shell four times. Only the finest
// signed condensate changes. Keep the entire prelit table deliberately
// clear. A stale illumination table cannot be used for a solar shadow.
// This test runs without installed game data or a live weather service.
#include <array>
#include <random>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// A fixed weather supply isolates changes to the simulated condensate.
namespace nearsky {
inline float supplyScale=1.f;
inline void condensed(I,double,F& low,F& high){low=high=F(supplyScale);}
}
#include "near-sky-read.hpp"
}
#include "../simulate/near_volume.hpp"
#include <sys/wait.h>
#include <unistd.h>
namespace {
constexpr int grid=256,layers=32,weather=256;
void expect(bool success,const char* where){
    if(!success){std::fprintf(stderr,"cloud_sun %s\n",where);std::exit(1);}
}
void fixture(FILE* file,int deck,int8_t density){
    NearHead h{};h.weather=weather;h.kinds=KINDS_;
    const int kind=deck?ICE:FAIR;
    SkyTile t;t.head.n=grid;t.head.m=layers;t.head.step=40.f;t.head.wide=240.f;
    t.head.most=.007f;t.head.cover=1.f;t.head.top=t.head.step*layers;
    t.thick.assign(grid*grid*layers,-40);
    for(int z=6;z<26;++z)
        std::fill_n(t.thick.begin()+z*grid*grid,grid*grid,density);
    t.light.assign(grid*grid*layers/64*SkyTile::LIGHTS,255);
    Out out{file};out.put(&h,sizeof h);out.even();
    std::vector<double> curve;double depth=0.;
    packVolume(out,h,kind,t,curve,depth,true);
    auto& k=h.kind[kind];for(int i=0;i<256;i++)k.need[i]=uint8_t(std::min(i,128));
    out.even();h.eddies=out.at;
    std::vector<int8_t> empty(EDDY*EDDY*EDDY,0);out.put(empty.data(),empty.size());
    NearPlace cell{};cell.kind=uint8_t(deck?(kind<<4)|NONE:kind|(NONE<<4));
    cell.cover=cell.high_cover=255;cell.base=40;cell.high_base=100;cell.stretch=128;cell.high_thick=150;
    std::vector<NearPlace> cells(6*weather*weather,cell);
    h.map=out.at;out.put(cells.data(),cells.size()*sizeof cell);h.bytes=out.at;
    std::rewind(file);expect(std::fwrite(&h,sizeof h,1,file)==1,"write header");
    std::vector<uint8_t> columns(k.N*k.N*4);
    for(int i=0;i<k.N*k.N;i++){columns[4*i+2]=239;columns[4*i+3]=255;}
    expect(!std::fseek(file,k.columns,SEEK_SET)&&std::fwrite(columns.data(),1,columns.size(),file)==columns.size()&&!std::fflush(file),"write columns");
}
struct Result {float beam[2]{},lens[2]{},projected[2]{},above[2]{},broad[2]{};};
Result measure(int deck,int8_t density){
    using namespace peri;
    auto* f=std::tmpfile();expect(f!=nullptr,"temporary file");
    fixture(f,deck,density);
    std::string path="/proc/self/fd/"+std::to_string(fileno(f));
    setenv("PERI_NEAR_SKY",path.c_str(),1);
    expect(nearsky::there(),"load");
    Result out;
    const V up=norm(V(.123f,.928f,.444f)),side=norm(cross(up,V(0,0,1)));
    for(int k=0;k<2;k++){
        const V d=norm(up+side*float(k));
        const F h=.00779f;
        const V p=up*(10.f+h);
        const F stop[1]={128.f};F y[nearsky::fields];
        auto detector=[&](float width){
            nearsky::look(p,h,d,d,F(width),0.,stop,y,0);
            return y[4].v[0];
        };
        out.lens[k]=detector(.008f);
        out.projected[k]=detector(.18f);
        out.beam[k]=nearsky::shade(up,p,h,d,0.).v[0];
        out.broad[k]=nearsky::shade(up,p,h,d,0.,F(.0016f),.00465f,0).v[0];
        out.above[k]=nearsky::shade(up,up*(10.f+.034f),F(.034f),d,0.).v[0];
    }
    // Exercise both the private and the shared column lookup. If one
    // pixel supplies the direction or validity of a whole SIMD packet,
    // a lane permutation must expose it. All active lookups are finite.
    F selected(0),altitude(.00779f);
    V rays(0);
    for(int n=0;n<16;n++){
        const V axis=norm(up+side*((n&1)?1.f:0.f));
        rays.x.v[n]=axis.x.v[0];rays.y.v[n]=axis.y.v[0];rays.z.v[n]=axis.z.v[0];
        selected.v[n]=out.beam[n&1];
    }
    const V seaPoint=up*(10.f+altitude);
    const F mixed=nearsky::shade(up,seaPoint,altitude,rays,0.);
    for(int n=0;n<16;n++)expect(mixed.v[n]==selected.v[n],"mixed axes");
    if(density==16){
        const V axis=norm(up+side);
        const auto pass=[&](float width,unsigned generation,double instant=0.){
            return nearsky::shade(up,seaPoint,altitude,axis,instant,F(width),.00465f,generation).v[0];
        };
        // A new physical forecast may be inserted without advancing the
        // game clock. A later rollback must recover the first result.
        const float initial=pass(0,51);
        nearsky::supplyScale=0.f;
        const float changed=pass(0,52);
        nearsky::supplyScale=1.f;
        const float restored=pass(0,53);
        expect(changed>initial+.25f&&restored==initial,"weather generation");
        // Walk from individual rays out to order-kilometre footprints.
        // Look up each value out of order after the clock and area change.
        auto grid=std::make_unique<nearsky::SolarMap>();
        grid->source(axis,.008f,0.,0);
        for(int k=0;k<grid->levels;k++){
            const float edge=std::ldexp(grid->heightStep/8.f,k);
            const float value=pass(edge,54);
            const float left=pass(std::nextafter(edge,0.f),54);
            const float right=pass(std::nextafter(edge,1.f),54);
            expect(value>=0.f&&value<=1.f&&std::abs(left-right)<1.e-4f,"continuous footprint");
            (void)pass(0,54,1024.);
            expect(pass(edge,54)==value,"date recovery");
        }
        // Straddle the cube seam at a constant incidence angle and test
        // the rays on both sides against the same physical shell.
        for(float width:{0.f,.0016f}){
            const auto beam=[&](float a){
                const V n=norm(V(.7f,a,.13f));
                return nearsky::shade(n,n*(10.f+altitude),altitude,n,0.,width,.00465f,55).v[0];
            };
            const float left=beam(std::nextafter(.7f,0.f)),right=beam(std::nextafter(.7f,1.f));
            expect(std::isfinite(left)&&std::abs(left-right)<1.e-5f,"cube seam");
        }
    }
    std::fclose(f);return out;
}
Result isolated(int deck,int8_t density){
    int ends[2];expect(!pipe(ends),"pipe");std::fflush(nullptr);
    pid_t pid=fork();expect(pid>=0,"fork");
    if(pid==0){
        close(ends[0]);const auto r=measure(deck,density);
        expect(write(ends[1],&r,sizeof r)==sizeof r,"write result");_exit(0);
    }
    close(ends[1]);Result result;
    const auto got=read(ends[0],&result,sizeof result);close(ends[0]);
    int status=0;
    expect(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&!WEXITSTATUS(status)&&got==sizeof result,"child");
    return result;
}
}
int main(){
    int issues=0;
    for(int deck=0;deck<2;deck++){
        Result r[4];int i=0;
        for(int density:{-40,16,96,-40}){
            const auto v=r[i++]=isolated(deck,int8_t(density));
            for(int j=0;j<2;j++){
                std::printf("deck %d density %d beam %d T %.7f lens %.7f projected %.7f above %.7f broad %.7f\n",deck,density,j,v.beam[j],v.lens[j],v.projected[j],v.above[j],v.broad[j]);
                if(!(v.above[j]>.9999f&&std::abs(v.beam[j]-v.lens[j])<.025f))++issues;
            }
        }
        for(int j=0;j<2;++j){
            auto moves=[&](auto field){
                const float a=(r[0].*field)[j],b=(r[1].*field)[j],c=(r[2].*field)[j],d=(r[3].*field)[j];
                return a>.9999f&&a==d&&a>b+.01f&&b>c+.01f&&c<.5f&&c>=0.f;
            };
            if(!moves(&Result::beam)||!moves(&Result::lens)||!moves(&Result::projected)||!moves(&Result::broad))++issues;
        }
    }
    std::printf("cloud_sun failures %d\n",issues);return issues?1:0;
}
