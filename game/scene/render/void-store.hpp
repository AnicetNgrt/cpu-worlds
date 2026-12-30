#pragma once
#include "plate-store.hpp"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>
// The field is signed, positive for air. One sample carries distance,
// diffuse sky exposure and a moisture tracer left by the aquifer.
namespace peri::caverns {
constexpr int nx=144,ny=88,nz=112,slice=nx*nz,volume=ny*slice;
constexpr int datum=19;
struct Site {
    double p[3],a[3],b[3],c[3],rise,cross,cell,key;
};
static_assert(sizeof(Site)==128);
struct Atlas {
    const uint32_t* words=nullptr;
    const Site* places=nullptr;
    uint32_t models=0,count=0;
    size_t bytes=0;
    int first[16384]{};
    std::vector<int> next;
    explicit Atlas(const char* path){
        if(!path){
            if(!plates::pelagos().header||!geo::fan::incision::active.header)return;
            path="maps/caves.pcv";
            struct stat status{};
            if(stat(path,&status)!=0){
                if(errno==ENOENT||errno==ENOTDIR)return;
                throw std::runtime_error("cannot inspect maps/caves.pcv");
            }
            if(!S_ISREG(status.st_mode))return;
        }else if(!*path)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("PERI_VOIDS not readable");
        struct stat st{};
        if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<128||st.st_size>1024*1024*1024){
            close(fd);throw std::runtime_error("invalid PERI_VOIDS file");
        }
        bytes=size_t(st.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("void mapping failed");
        auto h=static_cast<const uint32_t*>(p);models=h[3];count=h[11];
        bool ok=h[0]==0x31564350u&&h[1]==1&&h[2]==8201&&models>0&&models<=96&&
           h[4]==nx&&h[5]==ny&&h[6]==nz&&h[7]==datum&&h[8]==volume&&
           count>=1&&count<=100000&&h[12]==16&&
           plates::pelagos().header&&geo::fan::incision::active.header&&
           h[13]==plates::pelagos().header->check&&h[14]==geo::fan::incision::active.header->check&&
           bytes==128+size_t(models)*volume*4+size_t(count)*sizeof(Site)&&
           plates::check(h+32,bytes/4-32)==h[10];
        if(ok){
            places=reinterpret_cast<const Site*>(h+32+size_t(models)*volume);
            for(uint32_t i=0;i<count&&ok;i++){
                Site q=places[i];
                auto unit=[](const double*p){
                    double s=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];
                    return std::abs(s-1.)<2.e-6;
                };
                auto dot=[](const double* p,const double* t){return p[0]*t[0]+p[1]*t[1]+p[2]*t[2];};
                ok=unit(q.a)&&unit(q.b)&&unit(q.c)&&q.cell>.2&&q.cell<9.&&
                    std::abs(dot(q.a,q.b))<2.e-6&&std::abs(dot(q.b,q.c))<2.e-6&&std::abs(dot(q.a,q.c))<2.e-6&&
                    std::abs(dot(q.p,q.b)-10009000.)<3100.&&std::abs(dot(q.p,q.a))<.001&&std::abs(dot(q.p,q.c))<.001&&
                    std::abs(q.rise)<.55&&std::abs(q.cross)<.55&&
                    q.key>=0.&&q.key<models&&q.key==int(q.key);
                for(double v:q.p)ok=ok&&std::abs(v)<1.e8;
            }
        }
        if(!ok){
            munmap(p,bytes);
            throw std::runtime_error("invalid PERI_VOIDS envelope or locations");
        }
        words=h+32;
        std::fill(first,first+16384,-1);
        next.resize(count);
        for(uint32_t i=0;i<count;i++){
            int k=std::clamp(int((places[i].b[0]+1.)*8192.),0,16383);
            next[i]=first[k];first[k]=int(i);
        }
    }
    Atlas(const Atlas&)=delete;
    Atlas& operator=(const Atlas&)=delete;
    ~Atlas(){if(words)munmap(const_cast<uint32_t*>(words-32),bytes);}
};
inline const Atlas atlas(std::getenv("PERI_VOIDS"));

// A cave occupies at most two neighbouring x bins. Rejecting trees
// against the signed column keeps the ground controller, nearby stems,
// and the cached crown patches on identical roots.
inline bool soil(const double* dir){
    if(!atlas.words)return true;
    const int bin=std::clamp(int((dir[0]+1.)*8192.),0,16383);
    for(int k=std::max(0,bin-1);k<=std::min(16383,bin+1);k++)
        for(int i=atlas.first[k];i>=0;i=atlas.next[i]){
            const Site& q=atlas.places[i];
            double d0=(dir[0]-q.b[0])*10009000.;
            double d1=(dir[1]-q.b[1])*10009000.;
            double d2=(dir[2]-q.b[2])*10009000.;
            double radius=94.*q.cell+9.;
            if(d0*d0+d1*d1+d2*d2>radius*radius)continue;
            auto along=[&](const double* a){return (d0*a[0]+d1*a[1]+d2*a[2])/q.cell;};
            int u=int(std::floor(.5*nx+along(q.a))),v=int(std::floor(.5*nz+along(q.c)));
            if(unsigned(u)>=nx||unsigned(v)>=nz)continue;
            int index=volume*int(q.key)+nx*v+u;
            double radiusQ=(.92+5.73/q.cell)*256.;
            for(int y=datum-4;y<ny;y+=2)if(int(atlas.words[index+y*slice]&65535)-32768<radiusQ)return false;
        }
    return true;
}

}
