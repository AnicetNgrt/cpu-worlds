#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

// The same baked plan as the gateway. A seed alone is ambiguous on a planet.
namespace peri::geo::clearing {
struct Address {
    int32_t x=-2000000,y=0,z=0;
    bool before(Address p) const{return x<p.x||(x==p.x&&(y<p.y||(y==p.y&&z<p.z)));}
    uint32_t slot() const{return 501125321u*x+1136930381u*y+1720413743u*z;}
};
struct Plan {
    std::vector<Address> cells;
    uint32_t mask=0;
    explicit Plan(const char* path){
        if(!path||!*path)return;
        auto bad=[](){throw std::runtime_error("Rejected PERI_CIV_CLEAR_BOULDERS ground plan");};
        std::unique_ptr<FILE,decltype(&std::fclose)> f(std::fopen(path,"rb"),std::fclose);
        char header[8];
        if(!f||std::fread(header,1,8,f.get())!=8||std::memcmp(header,"PCLAST01",8)!=0)bad();
        auto word=[&]()->uint32_t{
            unsigned char w[4];
            if(std::fread(w,1,4,f.get())!=4)bad();
            return w[0]+(w[1]<<8)+(w[2]<<16)+(uint32_t(w[3])<<24);
        };
        uint32_t n=word(),check=word(),digest=2166136261u;
        if(n>2000000u)bad();
        mask=15;
        while(mask<2*n)mask=mask*2+1;
        cells.resize(mask+1);
        Address previous;
        for(uint32_t k=0;k<n;++k){
            Address p{int32_t(word()),int32_t(word()),int32_t(word())};
            if(!previous.before(p))bad();
            previous=p;
            for(int32_t v:{p.x,p.y,p.z}){
                if(v< -1400000||v>1400000)bad();
                digest=(digest^uint32_t(v))*16777619u;
            }
            uint32_t i=p.slot()&mask;
            while(cells[i].x!=-2000000)i=(i+1)&mask;
            cells[i]=p;
        }
        if(check!=digest||std::getc(f.get())!=EOF||std::ferror(f.get()))bad();
    }
    inline bool has(int x,int y,int z) const {
        uint32_t i=Address{x,y,z}.slot()&mask;
        for(;cells[i].x!=-2000000;i=(i+1)&mask){
            const auto& p=cells[i];
            if(p.x==x&&p.y==y&&p.z==z)return true;
        }
        return false;
    }
};
inline const Plan plan(std::getenv("PERI_CIV_CLEAR_BOULDERS"));
// The three integer coordinates fit exactly in floats at this wavelength.
// A lane can be in a different cell from both the camera and its neighbours.
__attribute__((noinline)) inline F removed(Vec origin,F u,F v,F w,F h){
    F found=0;
    for(unsigned i=0;i<sizeof(F)/sizeof(float);++i){
        if(!(h.v[i]>0.f))continue;
        if(plan.has(int(origin.x)+int(std::floor(u.v[i])),int(origin.y)+int(std::floor(v.v[i])),
                    int(origin.z)+int(std::floor(w.v[i]))))found.v[i]=1;
    }
    return found;
}
}

