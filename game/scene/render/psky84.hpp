#pragma once
#include <sys/mman.h>
#include <unistd.h>
#include <cstdint>
#include <cstddef>
#include <cerrno>
#include <cstring>

// Serialize the exact resident arrays for the v1 PSKY reader. No camera
// records, disk files or extra catalogue generation.
template<class Map,class Field> int peri_share_sky(const Map& sky,const Field& field){
    const auto& stars=field.census.objects;
    const auto& offsets=field.index.offsets;
    const auto& ids=field.index.ids;
    static_assert(sizeof(sky.packed())==4096u*4096u*4u);
    static_assert(sizeof(stars[0])==48 && sizeof(offsets[0])==4 && sizeof(ids[0])==4);
    if(stars.empty() || stars.size()>2000000u || ids.size()>32000000u ||
       offsets.size()!=6*288*288+1 || offsets[0] || offsets.back()!=ids.size())return -1;
    const std::uint32_t h[16]={0x594b5350,1,4096,(unsigned)stars.size(),(unsigned)ids.size()};
    const int fd=memfd_create("peri-psky",MFD_CLOEXEC);
    if(fd<0)return -1;
    auto put=[&](const void* block,std::size_t n){
        auto p=static_cast<const unsigned char*>(block);
        while(n){
            auto u=write(fd,p,n);
            if(u<0 && errno==EINTR)continue;
            if(u<=0)return false;
            p+=u;n-=u;
        }
        return true;
    };
    if(put(h,sizeof(h)) && put(sky.packed(),sizeof(sky.packed())) &&
       put(stars.data(),stars.size()*48) && put(offsets.data(),offsets.size()*4) &&
       put(ids.data(),ids.size()*4) && lseek(fd,0,SEEK_SET)==0)return fd;
    close(fd);
    return -1;
}

extern "C" void* peri_rt_create();
extern "C" void peri_rt_drop(void*);
extern "C" int peri_rt_draw(void*,const std::uint8_t*,int,int,int,int,std::uint8_t*,int);
// Exercise a valid off-screen, 64-pixel clear span before entry into service.
inline bool peri_warm_sky(){
    auto lane=peri_rt_create();
    if(!lane)return false;
    alignas(64) std::uint32_t q[227]{};
    q[0]=q[1]=64; q[3]=0x3f000000;
    q[9]=q[10]=q[14]=0x3f800000;
    q[177]=0xffffffffu;
    q[185]=1;
    q[186]=q[195]=0x3f800000;
    q[189]=q[197]=0x3b800000;
    q[190]=q[198]=0x38000000;
    q[207]=q[208]=q[211]=q[223]=0x3f800000;
    q[225]=0x52543501; q[226]=16;
    std::uint8_t out[192];
    int ok=peri_rt_draw(lane,reinterpret_cast<const std::uint8_t*>(q),0,64,0,1,out,INT32_MIN+64);
    peri_rt_drop(lane);
    return ok==1;
}
