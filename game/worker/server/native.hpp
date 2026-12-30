extern "C" void peri_live_convert(const uint8_t*,int,uint8_t*,int,uint8_t*,int,uint8_t*,int,int,int);
#pragma once
#include <x264.h>
#include <libyuv/convert.h>
#include <memory>
#include <map>
#include <stdexcept>
#include "boundary.hpp"
#include "cut.hpp"
#include <cstring>
namespace native420 {
using byte=uint8_t;
#define PERI_YUV_VECTOR __attribute__((target("avx512f,avx512vl,avx512bw,avx512vbmi,avx512vnni")))
// Duplicate green so the 150 luma coefficient splits into two signed
// weights. The masked load stays inside the last 16-pixel RGB group.
PERI_YUV_VECTOR inline __m512i samples(const byte* p){
    alignas(64) static constexpr byte channel[64]={
        0,1,2,1,3,4,5,4,6,7,8,7,9,10,11,10,
        12,13,14,13,15,16,17,16,18,19,20,19,21,22,23,22,
        24,25,26,25,27,28,29,28,30,31,32,31,33,34,35,34,
        36,37,38,37,39,40,41,40,42,43,44,43,45,46,47,46};
    auto src=_mm512_maskz_loadu_epi8(0xffffffffffffull,p);
    return _mm512_permutexvar_epi8(_mm512_load_si512(channel),src);
}
PERI_YUV_VECTOR inline __m128i pixels(__m512i row,__m512i weights,int bias){
    auto sum=_mm512_dpbusd_epi32(_mm512_set1_epi32(bias),row,weights);
    return _mm512_cvtepi32_epi8(_mm512_srli_epi32(sum,8));
}
PERI_YUV_VECTOR inline void block(const byte* top,const byte* bottom,byte* y0,byte* y1,byte* u,byte* v){
    auto a=samples(top),b=samples(bottom);
    auto y=_mm512_set1_epi32(77|(75<<8)|(29<<16)|(75<<24));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(y0),pixels(a,y,128));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(y1),pixels(b,y,128));
    // Two rounded byte averages, first vertically and then horizontally.
    // Adjacent pixels are then equal and receive alternating U,V weights.
    auto c=_mm512_avg_epu8(a,b);
    auto pair=_mm512_avg_epu8(c,_mm512_shuffle_epi32(c,_MM_PERM_CDAB));
    auto weights=_mm512_broadcast_i32x4(
        _mm_setr_epi8(-43,-84,127,0,127,-107,-20,0,-43,-84,127,0,127,-107,-20,0));
    auto uv=pixels(pair,weights,0x8080);
    auto split=_mm_shuffle_epi8(uv,_mm_setr_epi8(0,2,4,6,8,10,12,14,1,3,5,7,9,11,13,15));
    _mm_storel_epi64(reinterpret_cast<__m128i*>(u),split);
    _mm_storel_epi64(reinterpret_cast<__m128i*>(v),_mm_srli_si128(split,8));
}
PERI_YUV_VECTOR inline void rows(const byte* src,int stride,byte* y,int ys,byte* u,int us,byte* v,int vs,int w,int h){
    for(int row=0;row<h;row+=2){
        for(int x=0;x<w;x+=16)
            block(src+3*x,src+stride+3*x,y+x,y+ys+x,u+x/2,v+x/2);
        src+=2*stride;y+=2*ys;u+=us;v+=vs;
    }
}

#undef PERI_YUV_VECTOR
// The linked libyuv decides the exact conversion convention. Verify
// both a full row and an AVX2 remainder before taking this fast path.
inline bool compatible(){
    if(!__builtin_cpu_supports("avx512f")||!__builtin_cpu_supports("avx512bw")||
       !__builtin_cpu_supports("avx512vl")||!__builtin_cpu_supports("avx512vbmi")||!__builtin_cpu_supports("avx512vnni"))return false;
    constexpr int height=8;
    byte rgb[48*height*3],base[48*height*3/2],test[sizeof(base)];
    uint32_t state=0x16b72c31;
    for(auto& c:rgb){
        state^=state<<13;state^=state>>17;state^=state<<5;
        c=byte(state);
    }
    for(int w:{32,48}){
        const int n=w*height;
        if(libyuv::RAWToJ420(rgb,w*3,base,w,base+n,w/2,base+n+n/4,w/2,w,height))return false;
        rows(rgb,w*3,test,w,test+n,w/2,test+n+n/4,w/2,w,height);
        if(std::memcmp(base,test,n*3/2))return false;
    }
    return true;
}
inline void convert(const byte* src,int stride,byte* y,int ys,byte* u,int us,byte* v,int vs,int w,int h){
    static const bool enabled=compatible();
    if(enabled&&!(w&15)&&!(h&1))rows(src,stride,y,ys,u,us,v,vs,w,h);
    else libyuv::RAWToJ420(src,stride,y,ys,u,us,v,vs,w,h);
}
}

/** Private, per-view AVC context. The same 1080p AVX kernel writes RGB.
 * Convert an even number of rows while they are hot in L2. Each render task
 * owns complete 2x2 chroma footprints. No intermediate JPEG or extra sampler.
 */
struct NativeParams {
    uint32_t stream,crf,kbps,threads,preset,reset;
};
static_assert(sizeof(NativeParams)==24);
class Lane {
    x264_t* encoder=nullptr;
    x264_picture_t frame{};
    NativeParams params{};
    int64_t index=0;
    int rows=0,columns=1920;
    bool ok=false;
public:
    BoundaryHistory boundary;
    cut::Past past;                                           // PERI_SHARE_CUT only
    const x264_image_t& image()const{return frame.img;}
    // Rows y0 to y1 of a rectangle that kept old pixels (Y, U, V without gaps) into the encoder's picture.
    void putOld(const cut::Kept& b,unsigned y0,unsigned y1){
        auto& m=frame.img;const uint8_t* p=b.data.data();
        for(int k=0;k<3;++k){const unsigned d=k?2:1;for(unsigned r=(y0-b.y)/d;r<(y1-b.y)/d;++r)std::memcpy(m.plane[k]+size_t(b.y/d+r)*m.i_stride[k]+b.x/d,p+size_t(r)*(b.w/d),b.w/d);p+=size_t(b.w/d)*(b.h/d);}
    }
    uint64_t stamp=0;
    Lane()=default;
    Lane(const Lane&)=delete;
    Lane& operator=(const Lane&)=delete;
    ~Lane(){
        if(encoder)x264_encoder_close(encoder);
        if(ok)x264_picture_clean(&frame);
    }
    void open(NativeParams p,void(*tune)(x264_param_t&)=nullptr,const char* profile="baseline",int height=1080,int width=1920,x264_param_t* deferred=nullptr){
        if(height<32||height>1080||height%2)throw std::runtime_error("Invalid region height");
        if(width<32||width>1920||width%16)throw std::runtime_error("Invalid region width");
        rows=height;columns=width;
        x264_param_t storage;
        auto& xp=deferred?*deferred:storage;
        const char* presets[]={"ultrafast","superfast","veryfast"};
        if(p.preset>2||p.threads>16||p.threads<1||p.crf<8||p.crf>31||p.kbps>160000)
            throw std::runtime_error("Invalid AVC configuration");
        if(x264_param_default_preset(&xp,presets[p.preset],"zerolatency")<0)throw std::runtime_error("Preset error");
        xp.i_width=width;xp.i_height=height;xp.i_csp=X264_CSP_I420;
        xp.i_fps_num=60;xp.i_fps_den=1;
        xp.i_timebase_num=1;xp.i_timebase_den=60;
        xp.i_keyint_max=600;xp.i_keyint_min=1;xp.i_scenecut_threshold=0;
        xp.i_threads=p.threads;xp.b_sliced_threads=1;
        xp.rc.i_rc_method=X264_RC_CRF;xp.rc.f_rf_constant=p.crf;
        xp.rc.i_vbv_max_bitrate=p.kbps;xp.rc.i_vbv_buffer_size=p.kbps/4;
        xp.b_annexb=1;xp.b_repeat_headers=1;xp.i_bframe=0;xp.b_vfr_input=0;
        xp.vui.b_fullrange=1;xp.vui.i_colmatrix=6;
        xp.vui.i_colorprim=1;xp.vui.i_transfer=1;
        xp.i_level_idc=42;xp.i_log_level=X264_LOG_ERROR;
        if(tune)tune(xp);
        if(x264_param_apply_profile(&xp,profile))throw std::runtime_error("AVC profile error");
        // Construction of the encoder uses no picture data. Allocate its
        // destination now, so disjoint RGB tasks can convert immediately.
        if(!deferred)encoder=x264_encoder_open(&xp);
        if((!deferred&&!encoder)||x264_picture_alloc(&frame,X264_CSP_I420,width,height))throw std::runtime_error("AVC init error");
        params=p;
        ok=true;
    }
    bool finishOpen(x264_param_t& xp){
        encoder=x264_encoder_open(&xp);
        return encoder!=nullptr;
    }
    bool matches(const NativeParams& p,int height=1080,int width=1920)const{
        return ok&&width==columns&&height==rows&&params.crf==p.crf&&params.kbps==p.kbps&&params.threads==p.threads&&params.preset==p.preset;
    }
    void convert(const uint8_t* src,int offset,int h){
        auto& m=frame.img;
        peri_live_convert(src,columns*3,m.plane[0]+offset*m.i_stride[0],m.i_stride[0],
            m.plane[1]+offset/2*m.i_stride[1],m.i_stride[1],
            m.plane[2]+offset/2*m.i_stride[2],m.i_stride[2],columns,h);
    }
    // A rectangle that is 4:2:0 already; x, row, w and h even.
    void place(const uint8_t* y,const uint8_t* u,const uint8_t* v,int w,int x,int row,int h){
        auto& m=frame.img;
        for(int r=0;r<h;++r)std::memcpy(m.plane[0]+(row+r)*m.i_stride[0]+x,y+r*w,w);
        for(int r=0;r<h/2;++r){
            std::memcpy(m.plane[1]+(row/2+r)*m.i_stride[1]+x/2,u+r*(w/2),w/2);
            std::memcpy(m.plane[2]+(row/2+r)*m.i_stride[2]+x/2,v+r*(w/2),w/2);
        }
    }
    bool encode(bool reset,std::vector<uint8_t>& dest,x264_picture_t* evidence=nullptr){
        frame.i_type=!index||reset?X264_TYPE_IDR:X264_TYPE_AUTO;
        frame.i_pts=index++;
        int n=0;x264_nal_t *nals=nullptr;x264_picture_t out;
        const int bytes=x264_encoder_encode(encoder,&nals,&n,&frame,&out);
        if(bytes<=0||!n)throw std::runtime_error("AVC output failure");
        if(evidence)*evidence=out;
        dest.assign(nals[0].p_payload,nals[0].p_payload+bytes);
        return out.b_keyframe;
    }
};
// Bounded number of reference chains. A context evicted between requests
// always starts on a fresh IDR, never a delta against somebody else's view.
struct NativePool {
    struct Pending {
        x264_param_t params;
        std::unique_ptr<Lane> retired;
        bool needed=false;
        bool begin(Lane& lane){
            retired.reset();
            return lane.finishOpen(params);
        }
    };
    std::map<unsigned,std::unique_ptr<Lane>> streams;
    uint64_t sequence=0;
    Lane* get(const NativeParams& p,int height=1080,int width=1920,Pending* opening=nullptr){
        // A pilot can own several cropped bands on one VM. Keep those
        // independent reference chains warm when a second pilot joins.
        if(!streams.count(p.stream)&&streams.size()>=12){
            auto victim=std::min_element(streams.begin(),streams.end(),[](auto& a,auto& b){
                return a.second->stamp<b.second->stamp;
            });
            if(opening)opening->retired=std::move(victim->second);
            streams.erase(victim);
        }
        auto& l=streams[p.stream];
        if(!l||!l->matches(p,height,width)){
            if(opening){
                if(l)opening->retired=std::move(l);
                opening->needed=true;
            }
            l=std::make_unique<Lane>();
            l->open(p,nullptr,"baseline",height,width,opening?&opening->params:nullptr);
        }
        l->stamp=++sequence;
        return l.get();
    }
};
