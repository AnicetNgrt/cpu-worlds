#pragma once
extern "C" int peri_rt_j420(const uint8_t*,int,uint8_t*,int,uint8_t*,int,uint8_t*,int,int,int);
extern "C" __attribute__((noinline)) void peri_live_convert(const uint8_t* src,int stride,
        uint8_t* y,int ys,uint8_t* u,int us,uint8_t* v,int vs,int width,int height){
    // Region lanes own complete row spans, including the stride's padding.
    if(peri_rt_j420(src,stride,y,ys,u,us,v,vs,width,height)!=1)
        native420::convert(src,stride,y,ys,u,us,v,vs,width,height);
}
