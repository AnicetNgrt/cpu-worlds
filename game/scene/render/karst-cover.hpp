#pragma once
#include "parts.hpp"
#include "plate-store.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
// Share of limestone at a place: 0 none, 1 all. From the list of regions in PERI_KARST
// (<folder>/karst.pkl) and nothing else: no camera, no loading state, no cache. Without the
// list it is 0 everywhere. server/karst-cover.mjs gives the same bits; keep both in step.
namespace peri::karst {
// Raise this, here and in server/karst-cover.mjs, whenever the ground or its water changes for
// the same files. It is part of the digest.
constexpr uint32_t model=1;
struct Sheet {
    const uint32_t* w=nullptr;size_t n=0;
    explicit Sheet(const std::string& path){
        const int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC);struct stat s{};
        if(fd<0)throw std::runtime_error("PERI_KARST: cannot read "+path);
        if(fstat(fd,&s)!=0||!S_ISREG(s.st_mode)||s.st_size<256||s.st_size%4){close(fd);throw std::runtime_error("PERI_KARST: bad file "+path);}
        n=size_t(s.st_size)/4;void* p=mmap(nullptr,n*4,PROT_READ,MAP_PRIVATE,fd,0);close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("PERI_KARST: mapping failed");
        w=static_cast<const uint32_t*>(p);                  // kept for the life of the process
    }
};
struct Extent {double at[3],e[3],f[3],half,reach;const float* share;int n;};
struct Cover {
    std::vector<Extent> all;
    // Of the bytes read: list, headers and, through their checked sums, the contents. 0 without a list.
    uint32_t digest=0,incision=0,rivers=0;
    static float real(uint32_t w){float f;std::memcpy(&f,&w,4);return f;}
    static void need(bool ok){if(!ok)throw std::runtime_error("PERI_KARST schema or data mismatch");}
    void blend(const uint32_t* w,size_t n){for(size_t k=0;k<n;k++)digest=(digest^w[k])*0x01000193u;}
    IN_FRAME explicit Cover(const char* path)
#ifdef PART_FRAME
    {
        if(!path||!*path)return;
        const std::string name(path),folder=name.substr(0,name.find_last_of('/')+1);const Sheet list(name);const uint32_t* h=list.w;const auto* crust=plates::pelagos().header;
        need(h[0]==0x314c4b50u&&h[1]==1&&h[2]>0&&h[3]>0&&h[3]<=64&&list.n==32+32*size_t(h[3])&&crust&&h[4]==crust->check&&plates::check(h+32,list.n-32)==h[9]);
        incision=h[5];rivers=h[6];
        digest=0x811c9dc5u;blend(&model,1);blend(h,list.n);
        for(uint32_t k=0;k<h[3];k++){
            const uint32_t* q=h+32+32*k;char id[9];std::snprintf(id,9,"%08x",q[11]);const Sheet file(folder+"karst-"+id+".kct");const uint32_t* w=file.w;
            need(file.n==q[12]&&w[0]==0x3254434bu&&w[1]==1&&w[2]==h[4]&&w[3]==h[5]&&w[4]==h[6]&&w[5]==q[11]&&w[24]==h[7]&&file.n==64+size_t(w[39])&&plates::check(w+64,file.n-64)==w[5]&&!std::memcmp(w+6,q,44));
            const size_t plain=size_t(w[17])*w[17];need(w[17]>4&&w[17]<4096&&w[19]>4&&w[19]<16384&&64+plain+size_t(w[19])*w[19]<=file.n);
            Extent r;for(int a=0;a<3;a++){r.at[a]=int32_t(q[a]);r.e[a]=real(q[3+a]);r.f[a]=real(q[6+a]);}
            r.half=.5*double(real(q[9]));r.reach=real(q[13]);r.n=int(w[19]);r.share=reinterpret_cast<const float*>(w+64+plain);all.push_back(r);blend(w,64);
        }
    }
#else
    ;
#endif
};
// Defined after plates::active, so that one is already loaded.
inline const Cover active(std::getenv("PERI_KARST"));
inline bool enabled(){return !active.all.empty();}
// x, y, z: metres from the centre of the planet, on the sphere of radius 1e7, as a drainage node
// holds them. The river network calls this as karst::cover.
inline double cover(double x,double y,double z){
    for(const auto& r:active.all){
        const double a=x-r.at[0],b=y-r.at[1],c=z-r.at[2];if(!(a*a+b*b+c*c<r.reach*r.reach))continue;
        double u=(a*r.e[0]+b*r.e[1]+c*r.e[2]+r.half)/32.,v=(a*r.f[0]+b*r.f[1]+c*r.f[2]+r.half)/32.;const double top=double(r.n)-1.01;
        u=u<top?u:top;v=v<top?v:top;u=0.>u?0.:u;v=0.>v?0.:v;
        const int i=int(u),j=int(v);const double s=u-double(i),t=v-double(j);const float* f=r.share+size_t(j)*r.n+i;const float* g=f+r.n;
        const double p=double(f[0])+(double(f[1])-double(f[0]))*s,q=double(g[0])+(double(g[1])-double(g[0]))*s;double w=p+(q-p)*t;
        w=w<0.?0.:w>1.?1.:w;return w*w*(3.-2.*w);
    }
    return 0.;
}
}
