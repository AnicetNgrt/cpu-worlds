#pragma once
#include "plate-store.hpp"
#include <algorithm>
#include <cmath>

namespace peri::geo::paleo {
struct Archive {
    const uint32_t *geometry=nullptr,*texture=nullptr,*state=nullptr;
    unsigned n=0,stride=0,checksum=0;
    unsigned m=0,across=0;      // cells on a side of the two sheets of colour, which may be coarser than the ground; and their stride
    explicit Archive(int body,int series,unsigned radius,const char* key,const char* regular){
#ifdef PERI_EROSION_BAKE
        return;
#endif
        const char* path=std::getenv(key);
        if(!path){
            path=regular;
            struct stat status{};
            if(stat(path,&status)!=0){
                if(errno==ENOENT||errno==ENOTDIR)return;
                throw std::runtime_error("cannot inspect planetary geology");
            }
            if(!S_ISREG(status.st_mode))return;
        }else if(!*path)return;
        const int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("planetary atlas not readable");
        struct stat st{};
        if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<128||st.st_size>1024*1024*1024){
            close(fd);throw std::runtime_error("invalid planetary atlas file");
        }
        size_t bytes=size_t(st.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("planetary atlas mapping failed");
        auto h=static_cast<const uint32_t*>(p);n=h[4];stride=h[5];m=h[11]?h[11]:n;across=m+2;
        bool ok=h[0]==0x31414750u&&h[1]==1&&h[2]==unsigned(series)&&h[3]==unsigned(body)&&
           n>=128&&n<=8192&&!(n&(n-1))&&stride==n+2&&h[6]==radius&&
           h[7]==3&&h[8]>0&&h[8]<=4096&&size_t(h[9])*4==bytes&&
           m>=128&&m<=n&&!(m&(m-1))&&bytes==128+(size_t(stride)*stride+2*size_t(across)*across)*4&&plates::check(h+32,bytes/4-32)==h[10];
        if(!ok){munmap(p,bytes);throw std::runtime_error("incompatible planetary atlas");}
        geometry=h+32;texture=geometry+stride*stride;state=texture+across*across;
        checksum=h[10];
    }
};
inline const Archive cinder(2,8701,1420000,"PERI_CINDER","maps/cinder.pga");
inline const Archive vesper(3,21501,14000000,"PERI_VESPER","maps/vesper.pga");
inline const Archive glacia(4,8501,11000000,"PERI_GLACIA","maps/glacia.pga");
inline const Archive* archive(int id){
    if(id==2&&cinder.geometry)return &cinder;
    if(id==3&&vesper.geometry)return &vesper;
    if(id==4&&glacia.geometry)return &glacia;
    return nullptr;
}
}
