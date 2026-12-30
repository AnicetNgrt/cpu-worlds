#pragma once
extern "C" void* peri_rt_create();
extern "C" void peri_rt_drop(void*);
extern "C" int peri_rt_draw(void*,const uint8_t*,int,int,int,int,uint8_t*,int);
extern "C" int peri_rt_film(const float*,const uint32_t*,const float*,uint8_t*,int);
extern "C" int peri_rt_j420(const uint8_t*,int,uint8_t*,int,uint8_t*,int,uint8_t*,int,int,int);
namespace peri_native {
struct Stats { uint64_t film[3]{}, conversion{}, survey{}, delegated{}, rejected{}; };
static thread_local Stats stats{};
struct Owner {
    void* lane=peri_rt_create();
    ~Owner(){if(lane)peri_rt_drop(lane);}
};
}
extern "C" void peri_live_counts(uint64_t* out){
    const auto& s=peri_native::stats;
    out[0]=s.film[0];out[1]=s.film[1];out[2]=s.film[2];
    out[3]=s.conversion;out[4]=s.survey;out[5]=s.delegated;out[6]=s.rejected;
}
// Only complete survey snapshots supply a calibrated binary star and film trailer.
// Ordinary dynamic scene submissions reach peri_live_film from the scene itself.
extern "C" int peri_live_survey(const uint8_t* packet,size_t bytes,int left,int right,
                               int y0,int y1,uint8_t* image,int stride){
    if(!packet||!image||bytes!=908||stride<=0)return 0;
    static thread_local peri_native::Owner owner;
    if(!owner.lane||!peri_bind_fronts(owner.lane))return 0;
    const int ok=peri_rt_draw(owner.lane,packet,left,right,y0,y1,image,-stride);
    if(ok==1)peri_native::stats.survey+=uint64_t(right-left)*uint64_t(y1-y0);
    return ok;
}
// The RT57 trailer asks for a full dynamic scene, including the host's
// moving content, rasterized star detector, and per-pixel layer ordering.
// Keep these renderings on the mixed path until their equivalence is proven.
// Independent calibrated surveys have no RT57 dynamic-content marker.
extern "C" int peri_live_tile(const uint8_t* packet,int left,int right,int y0,int y1,
                              uint8_t* image,int stride){
    uint32_t tag;
    __builtin_memcpy(&tag,packet+900,4);
    if((tag&0xfffffffeu)==0x52543500u)return 0;
    return peri_live_survey(packet,908,left,right,y0,y1,image,stride);
}
extern "C" __attribute__((noinline)) int peri_live_film(const float* rgb,const uint32_t* params,
                                                   const float* table,uint8_t* out,int stage){
    const int ok=peri_rt_film(rgb,params,table,out,stage);
    if(ok==1)peri_native::stats.film[stage]+=params[19];
    else ++peri_native::stats.rejected;
    return ok;
}
extern "C" __attribute__((noinline)) void peri_live_convert(const uint8_t* src,int stride,
        uint8_t* y,int ys,uint8_t* u,int us,uint8_t* v,int vs,int width,int height){
    // Region lanes own complete row spans, including the stride's padding.
    if(peri_rt_j420(src,stride,y,ys,u,us,v,vs,width,height)==1){
        peri_native::stats.conversion+=uint64_t(width)*uint64_t(height);
        return;
    }
    ++peri_native::stats.delegated;
    native420::convert(src,stride,y,ys,u,us,v,vs,width,height);
}
