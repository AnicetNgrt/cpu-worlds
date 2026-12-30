#pragma once
// coder.hpp   A machine codes the area it draws itself: H.264 slices that need nothing but being put in order of their first macroblock (form A of step-part/step168-direct/README.md). No second machine, no pixels on the wire.
//
// VERSION 1 of order and answer: literature/join-a/ORDER-1.txt (aa18). All numbers 32 bit, little endian. What is not named there must be 0; anything else is refused with an answer, never guessed.
// ORDER   Cmd{magic, id, cams 1, tiles = number of words, quality 106, grain 1}, camera (736 bytes, whole picture 1920 x 1080), words:
//   0 version 0x46410f01 (15 words before the parcels)   1 area   2 form: bit 0 IDR, bit 1 prediction from this machine's own last area (REFUSED TODAY, code 3), bits 8 to 15 shrink 1, 2, 4, bits 16 to 19 and 20 to 23 width and height of the drawn blocks in macroblocks, 0 = chosen here
//   3 CRF in hundredths   4 idr_pic_id   5 frame_num   6 pic_order_cnt_lsb   7 pic_parameter_set_id   8 log2_max_frame_num | pic_order_cnt_type << 8 | log2_max_pic_order_cnt_lsb << 16 | pic_init_qp << 24 (the PPS must have deblocking_filter_control_present 1, CAVLC, no redundant_pic_cnt)
//   9 player, 0 to 255   10 picture to lean on, 11 vector: 0 without bit 1   12 grid gx | gy << 8, even, 0 to 14: block x, y takes its pixels from 16 x - gx, 16 y - gy; x to 120, y to 68. What lies outside the picture is not drawn, the last row or column is repeated
//   13 useful until: ms after the order's arrival, 0 = always   14 number of parcels   15 the parcels: number of slices, then slices: first_mb | w << 16 | h << 24, and runs that fill w x h macroblocks: x | y << 8 | n << 16, bit 24 EMPTY (not drawn, flat grey), bit 25 INTRA (today every block is)
// SEVERAL ORDERS may wait at a machine: done in the order in which they came; a waiting one never disturbs the one in work. At most 64.
// DROP    Cmd{magic, id, cams 0, tiles = 4 x n bytes, quality 106, grain 1} and n areas (n = 0: all of that id): in work or waiting, they are not finished. Unknown ones: nothing happens. Only while an area is owed: any message calls a list of pieces (105) away, as ever.
// ANSWER  for each parcel, as soon as it is ready: size, id, part | 0xfffffc, us since the order | area, parcel, state, slices, spans, us drawing, us coding, us to the first finished block | slices x {first_mb, macroblocks, bytes} | spans x {x | y << 8 | n << 16, us} | NAL units, start codes included
//   state: bit 0 last of this area, bit 1 all blocks intra, bits 8 to 15 = 1. EVERY ORDER ENDS WITH ONE ANSWER THAT HAS BIT 0. Not finished: parcel 0xffffffff, nothing behind the 48 bytes, state = 1 | 1 << 8 | code << 16, "us drawing" = number of the word that was wrong.
//   code: 1 version, 2 length or parcels, 3 value or bit not allowed or not done here, 4 the area to lean on is not there, 5 too late, 6 fault while drawing or coding, 7 dropped
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <x264.h>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <omp.h>
#include <vector>
namespace coder {
constexpr uint32_t order=106,answer=0xfffffcu,can=0x80000u;                 // can: bit of the card after the greeting
constexpr uint32_t version=0x46410f01u;
enum Code:uint32_t {good=0,unknown=1,length=2,value=3,absent=4,late=5,fault=6,dropped=7};
struct Wrong {uint32_t code=good,word=0;};
inline std::vector<uint8_t> without(uint32_t id,uint32_t area,Wrong w,uint32_t since){
    static std::atomic<long long> told{0};const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();auto last=told.load();
    if(w.code!=dropped&&now-last>=1000&&told.compare_exchange_strong(last,now))std::fprintf(stderr,"CODER order %u area %u not done: code %u, word %u\n",id,area,w.code,w.word);
    const uint32_t m[12]={48,id,0x40000000u|answer,since,area,0xffffffffu,1u|1u<<8|w.code<<16,0,0,w.word,0,0};std::vector<uint8_t> v(48);std::memcpy(v.data(),m,48);return v;
}
constexpr unsigned across=120,down=68,most=1u<<16;
struct Bits {
    const uint8_t* p;size_t n,at=0;
    unsigned one(){const unsigned v=at/8<n?p[at/8]>>(7-at%8)&1:0;++at;return v;}
    uint32_t u(unsigned k){uint32_t v=0;while(k--)v=v<<1|one();return v;}
    uint32_t ue(){unsigned z=0;while(z<32&&at<8*n&&!one())++z;return z?(1u<<z)-1+u(z):0;}
    int se(){const uint32_t v=ue();return v&1?int(v/2+1):-int(v/2);}
};
struct Pen {
    std::vector<uint8_t> to;uint64_t hold=0;unsigned k=0;
    void u(unsigned n,uint32_t v){hold=hold<<n|(n<32?v&((1u<<n)-1):v);k+=n;while(k>=8){k-=8;to.push_back(uint8_t(hold>>k));}}
    void ue(uint32_t v){unsigned n=0;for(uint32_t a=v+1;a>1;a>>=1)++n;u(n,0);u(n+1,v+1);}
    void se(int v){ue(v>0?2u*unsigned(v)-1:2u*unsigned(-v));}
};
inline std::vector<uint8_t> bare(const uint8_t* p,size_t n){std::vector<uint8_t> v;v.reserve(n);unsigned z=0;for(size_t i=0;i<n;++i){if(z>=2&&p[i]==3){z=0;continue;}v.push_back(p[i]);z=p[i]?0:z+1;}return v;}
struct Sets {unsigned frame=4,type=2,poc=4;int qp=26;};                     // what a slice head needs of SPS and PPS
struct Head {bool idr=true;unsigned first=0,pps=0,frame=0,number=0,poc=0;Sets sets;};
// One slice from x264 (start code included) gets the head it has in the shared picture; the coded macroblocks stay bit for bit what they are.
inline void retitle(const uint8_t* p,size_t n,const Sets& own,const Head& want,std::vector<uint8_t>& out){
    size_t s=0;while(s+1<n&&!p[s])++s;++s;                                 // 00 00 (00) 01
    if(s>=n||(p[s]&31)!=5)throw std::runtime_error("not an intra slice");
    const auto d=bare(p+s+1,n-s-1);Bits r{d.data(),d.size()};
    r.ue();const unsigned kind=r.ue();if(kind%5!=2)throw std::runtime_error("not an intra slice");
    r.ue();r.u(own.frame);r.ue();if(own.type==0)r.u(own.poc);r.u(2);const int qp=own.qp+r.se();
    const unsigned filter=r.ue();int alpha=0,beta=0;if(filter!=1){alpha=r.se();beta=r.se();}
    Pen w;w.to.reserve(d.size()+16);
    w.ue(want.first);w.ue(2);          /* 2, not 7: P slices of others may stand beside it */w.ue(want.pps);w.u(want.sets.frame,want.frame);if(want.idr)w.ue(want.number);if(want.sets.type==0)w.u(want.sets.poc,want.poc);
    if(want.idr)w.u(2,0);else w.u(1,0);
    w.se(qp-want.sets.qp);w.ue(filter==1?1:2);if(filter!=1){w.se(alpha);w.se(beta);}
    size_t end=8*d.size();while(end&&!(d[(end-1)/8]>>(7-(end-1)%8)&1))--end;        // behind the stop bit
    if(end<=r.at)throw std::runtime_error("empty slice");
    while(r.at%8&&r.at<end)w.u(1,r.one());
    while(r.at+8<=end){w.u(8,d[r.at/8]);r.at+=8;}
    while(r.at<end)w.u(1,r.one());
    if(w.k)w.u(8-w.k,0);
    const uint8_t start[]={0,0,0,1,uint8_t(want.idr?0x65:0x61)};out.insert(out.end(),start,start+5);unsigned z=0;
    for(const uint8_t v:w.to){if(z>=2&&v<=3){out.push_back(3);z=0;}out.push_back(v);z=v?0:z+1;}
}
// An x264 context for one form of slice (w x h macroblocks). Intra only, so nothing is carried from picture to picture and any context can code any area.
class Small {
    x264_t* h=nullptr;x264_param_t xp{};x264_picture_t in{};bool ok=false;
public:
    Sets sets;const unsigned w,rows;unsigned crf;
    x264_image_t& image(){return in.img;}
    const x264_param_t& settings()const{return xp;}
    Small(unsigned w_,unsigned rows_,unsigned crf_,void(*tune)(x264_param_t&)=nullptr):w(w_),rows(rows_),crf(crf_){
        if(x264_param_default_preset(&xp,"superfast","zerolatency")<0)throw std::runtime_error("Preset error");
        xp.i_width=int(16*w);xp.i_height=int(16*rows);xp.i_csp=X264_CSP_I420;xp.i_fps_num=60;xp.i_fps_den=1;xp.i_timebase_num=1;xp.i_timebase_den=60;xp.b_vfr_input=0;
        xp.i_threads=1;xp.b_sliced_threads=0;xp.i_keyint_max=1;xp.i_scenecut_threshold=0;xp.i_bframe=0;xp.b_annexb=1;xp.b_repeat_headers=0;
        xp.rc.i_rc_method=X264_RC_CRF;xp.rc.f_rf_constant=float(crf)/100;xp.rc.f_qcompress=1;      // qcompress 1: the quantiser does not depend on the size of the slice
        xp.b_stitchable=1;xp.analyse.i_mv_range=32;                         // the head's start quantiser does not depend on the CRF; no large vector tables, there are no vectors
        xp.i_level_idc=42;xp.i_log_level=X264_LOG_ERROR;
        if(tune)tune(xp);
        if(x264_param_apply_profile(&xp,"baseline"))throw std::runtime_error("AVC profile error");
        h=x264_encoder_open(&xp);if(!h)throw std::runtime_error("AVC init error");
        if(x264_picture_alloc(&in,X264_CSP_I420,xp.i_width,xp.i_height)){x264_encoder_close(h);h=nullptr;throw std::runtime_error("AVC init error");}
        ok=true;x264_nal_t* nal=nullptr;int n=0;x264_encoder_headers(h,&nal,&n);
        for(int i=0;i<n;++i){
            const uint8_t* p=nal[i].p_payload;size_t s=0;while(!p[s])++s;const auto d=bare(p+s+2,size_t(nal[i].i_payload)-s-2);Bits r{d.data(),d.size()};
            if((p[s+1]&31)==7){r.u(24);r.ue();sets.frame=r.ue()+4;sets.type=r.ue();if(sets.type==0)sets.poc=r.ue()+4;}
            if((p[s+1]&31)==8){r.ue();r.ue();r.u(2);r.ue();r.ue();r.ue();r.u(3);sets.qp=26+r.se();}
        }
    }
    Small(const Small&)=delete;Small& operator=(const Small&)=delete;
    ~Small(){if(h)x264_encoder_close(h);if(ok)x264_picture_clean(&in);}
    // The coded slice stays valid until the next call.
    void code(unsigned crf_,const uint8_t*& p,size_t& n,x264_picture_t* shown=nullptr){
        if(crf_!=crf){crf=crf_;xp.rc.f_rf_constant=float(crf)/100;if(x264_encoder_reconfig(h,&xp))throw std::runtime_error("AVC reconfiguration error");}
        in.i_type=X264_TYPE_IDR;++in.i_pts;x264_nal_t* nal=nullptr;int k=0;x264_picture_t out;const int bytes=x264_encoder_encode(h,&nal,&k,&in,&out);if(shown)*shown=out;
        for(int i=0;bytes>0&&i<k;++i)if(nal[i].i_type==NAL_SLICE_IDR){p=nal[i].p_payload;n=size_t(nal[i].i_payload);return;}
        throw std::runtime_error("AVC output failure");
    }
};
class Pool {
    std::mutex gate;std::vector<std::unique_ptr<Small>> idle;              // the one used last stands at the end; 48 are kept, whatever their form: areas change their height all the time
public:
    std::unique_ptr<Small> take(unsigned w,unsigned h,unsigned crf){
        {std::lock_guard l(gate);for(size_t k=idle.size();k--;)if(idle[k]->w==w&&idle[k]->rows==h){auto a=std::move(idle[k]);idle.erase(idle.begin()+long(k));return a;}}
        return std::make_unique<Small>(w,h,crf);
    }
    void give(std::unique_ptr<Small> a){std::unique_ptr<Small> old;std::lock_guard l(gate);if(idle.size()>=48){old=std::move(idle.front());idle.erase(idle.begin());}idle.push_back(std::move(a));}
};
struct Slice {unsigned first=0,w=0,h=0,parcel=0;std::vector<uint32_t> from;};
constexpr uint32_t nothing=1u<<24;
struct Order {uint32_t area=0,crf=0;int shrink=1,gx=0,gy=0;unsigned until=0;unsigned wide=0,high=0;Head head;std::vector<Slice> slices;std::vector<unsigned> parcels;};      // parcels: slices in each
inline Wrong read(const std::vector<uint32_t>& v,Order& o){
    o={};if(v.empty()||v[0]!=version)return {unknown,0};
    if(v.size()<16)return {length,uint32_t(v.size())};
    const uint32_t form=v[2];o.area=v[1];o.head.idr=form&1;o.shrink=int(form>>8&255);o.wide=form>>16&15;o.high=form>>20&15;
    if((form&0xff0000feu)||(o.shrink!=1&&o.shrink!=2&&o.shrink!=4)||o.wide>8||o.high>4||o.high==3)return {value,2};
    o.crf=v[3];if(o.crf>5100)return {value,3};
    o.head.number=v[4];if(o.head.number>65535)return {value,4};
    o.head.frame=v[5];o.head.poc=v[6];o.head.pps=v[7];if(o.head.pps>255)return {value,7};
    auto& s=o.head.sets;s.frame=v[8]&255;s.type=v[8]>>8&255;s.poc=v[8]>>16&255;s.qp=int(v[8]>>24);
    if(s.frame<4||s.frame>16||s.type>2||s.type==1||(s.type==0?s.poc<4||s.poc>16:s.poc!=0)||s.qp>51)return {value,8};
    if(o.head.frame>>s.frame)return {value,5};
    if(s.type==0?o.head.poc>>s.poc:o.head.poc)return {value,6};
    if(v[9]>255)return {value,9};
    if(v[10])return {value,10};
    if(v[11])return {value,11};
    o.gx=int(v[12]&255);o.gy=int(v[12]>>8&255);if(v[12]>>16||o.gx>14||o.gy>14||(o.gx|o.gy)&1)return {value,12};
    o.until=v[13];const unsigned n=v[14];if(!n||n>1024)return {length,14};
    size_t at=15;const auto here=[&](uint32_t code){return Wrong{code,uint32_t(at)};};
    for(unsigned p=0;p<n;++p){
        if(at>=v.size())return here(length);
        const unsigned k=v[at];if(!k||k>8160)return here(length);
        ++at;o.parcels.push_back(k);
        for(unsigned j=0;j<k;++j){
            if(at>=v.size())return here(length);
            Slice a;a.first=v[at]&65535;a.w=v[at]>>16&255;a.h=v[at]>>24;a.parcel=p;if(!a.w||!a.h||a.w>across||a.h>2*down)return here(value);      // areas in narrow streams are taller than the picture
            ++at;
            for(unsigned have=0;have<a.w*a.h;){
                if(at>=v.size())return here(length);
                const uint32_t r=v[at];const unsigned x=r&255,y=r>>8&255,m=r>>16&255;if(!m||m>a.w*a.h-have)return here(length);
                if(r>>26||(!(r&nothing)&&(x+m>across+1||y>down)))return here(value);
                ++at;a.from.push_back(r);have+=m;
            }
            o.slices.push_back(std::move(a));
        }
    }
    return at==v.size()?Wrong{}:here(length);
}
struct Part {int first=0,last=0,left=0,right=0;};                           // rows and columns of the picture that is drawn
// Draws and codes. paint(x, y, w, rows, to, stride, part): part = where all of this order lies, whole tiles of 32: only for that the plants are made. RGB of a part of the picture, any place, w at most 128, rows at most 128; shrink > 1: x and w multiples of 16, of the picture with 1/shrink of the pixels per axis. toYuv: as native420::convert. send: one whole message, from any thread.
// look: called by the threads between two blocks; it may set stop to a code. Answer: every parcel was sent.
template<class Paint,class Yuv,class Send,class Now,class Look> bool run(const Order& o,uint32_t id,Pool& pool,const Paint& paint,const Yuv& toYuv,const Send& send,const Now& now,const Look& look,std::atomic<bool>& failed,std::atomic<uint32_t>& stop){
    struct Run {unsigned slice,at,x,y,n;};                                 // blocks side by side in the picture; at: the first one's place in its slice
    struct Bar {unsigned run;int from,to;};                                // a part of a run that one thread draws: columns of the screen
    struct Work {std::atomic<unsigned> left{0};std::vector<uint8_t> rgb,nal;std::vector<std::atomic<uint32_t>> cost;uint32_t us=0;};      // cost: ns of each macroblock
    struct Parcel {std::atomic<unsigned> left{0};};
    std::vector<Run> runs;std::vector<Bar> bars;std::vector<Work> work(o.slices.size());std::vector<Parcel> parcels(o.parcels.size());std::atomic<unsigned> open{unsigned(o.parcels.size())};
    for(unsigned p=0;p<o.parcels.size();++p)parcels[p].left=o.parcels[p];
    std::vector<size_t> begin(o.slices.size()+1,0);
    // Blocks: as large as the threads can share evenly, about three for each thread, up to 128 x 64 pixels.
    unsigned cells=0;for(const auto& s:o.slices)for(const uint32_t r:s.from)if(!(r&nothing))cells+=r>>16&255;
    const unsigned share=cells/unsigned(3*omp_get_max_threads()),wide=o.wide?o.wide:share>=24?8:4,high=o.high?o.high:share/wide>=4?4:share/wide>=2?2:1;
    for(unsigned k=0;k<o.slices.size();++k){
        const auto& s=o.slices[k];unsigned at=0;begin[k]=runs.size();const size_t before=bars.size();work[k].rgb.assign(768*size_t(s.w)*s.h,128);work[k].cost=std::vector<std::atomic<uint32_t>>(size_t(s.w)*s.h);
        for(const uint32_t r:s.from){
            const unsigned n=r>>16&255;
            if(!(r&nothing)){
                runs.push_back({k,at,r&255,r>>8&255,n});const int a=std::max(0,int(16*(r&255))-o.gx),b=std::min(1920,int(16*((r&255)+n))-o.gx),step=int(16*wide);
                for(int x=a;x<b;){const int e=std::min(b,(x/step+1)*step);bars.push_back({unsigned(runs.size()-1),x,e});x=e;}      // the drawer works 16 columns at a time: a cut anywhere else would draw some of them twice
            }
            at+=n;
        }
        if(bars.size()==before){if(runs.size()==begin[k])runs.push_back({k,0,0,0,0});bars.push_back({unsigned(runs.size()-1),0,0});}      // a slice with nothing to draw still has to be coded
        work[k].left=unsigned(bars.size()-before);
    }
    begin.back()=runs.size();
    // Rows of the same columns that lie one above the other are drawn together, on the grid's own lines of `high`.
    std::vector<unsigned> by(bars.size());for(unsigned k=0;k<by.size();++k)by[k]=k;
    std::sort(by.begin(),by.end(),[&](unsigned a,unsigned b){const auto &p=bars[a],&q=bars[b];return std::make_tuple(p.from,p.to,runs[p.run].y,a)<std::make_tuple(q.from,q.to,runs[q.run].y,b);});
    std::vector<std::vector<unsigned>> blocks;
    for(const unsigned k:by){
        const auto& a=bars[k];const unsigned y=runs[a.run].y;
        if(!blocks.empty()&&y%high&&a.to>a.from){const auto& b=bars[blocks.back().back()];if(b.from==a.from&&b.to==a.to&&runs[b.run].y+1==y){blocks.back().push_back(k);continue;}}
        blocks.push_back({k});
    }
    std::sort(blocks.begin(),blocks.end(),[](auto& a,auto& b){return a[0]<b[0];});              // in the order of the parcels
    Part part{1<<20,0,1<<20,0};
    for(const auto& b:blocks){                                             // the same rectangles that draw() asks for
        const int f=o.shrink,left=bars[b[0]].from,right=bars[b[0]].to,Y=int(16*runs[bars[b[0]].run].y)-o.gy,top=std::max(0,Y),bottom=std::min(1080,Y+int(16*b.size()));if(right<=left||bottom<=top)continue;
        const int x0=f==1?left:left/f&~15,x1=f==1?right:((right+f-1)/f+15)&~15;
        part.first=std::min(part.first,top/f&~31);part.last=std::max(part.last,((bottom+f-1)/f+31)&~31);part.left=std::min(part.left,x0&~31);part.right=std::max(part.right,(x1+31)&~31);
    }
    if(part.last<=part.first)part={0,1080/o.shrink,0,1920/o.shrink};
    part.last=std::min(part.last,1080/o.shrink);part.right=std::min(part.right,1920/o.shrink);
    std::atomic<uint32_t> first{0};const auto begun=now();
    const auto draw=[&](const std::vector<unsigned>& block){
        const int left=bars[block[0]].from,right=bars[block[0]].to,w=right-left,f=o.shrink,Y=int(16*runs[bars[block[0]].run].y)-o.gy,H=int(16*block.size()),top=std::max(0,Y),bottom=std::min(1080,Y+H),rows=bottom-top;
        if(w<=0||rows<=0)return;                                           // outside: stays grey, nobody sees it
        const size_t stride=3*size_t(w);std::vector<uint8_t> px(stride*size_t(H));auto *to=px.data(),*in=to+size_t(top-Y)*stride;
            if(f==1)paint(left,top,w,rows,in,w,part);
            else{
                const int c0=left/f,c1=(right+f-1)/f,r0=top/f,r1=(bottom+f-1)/f,x0=c0&~15,over=((c1+15)&~15)-x0,d=2*f;std::vector<uint8_t> small(3*size_t(over)*(r1-r0));        // small pixels: columns c0 to c1, rows r0 to r1
                paint(x0,r0,over,r1-r0,small.data(),over,part);
                const auto place=[&](int v,int lo,int hi,int& a,int& b,int& t){const int u=2*v+1-f+d;const int q=u/d-1;t=u%d;a=std::clamp(q,lo,hi-1);b=std::clamp(q+1,lo,hi-1);};      // between which two small pixels, and how far
                for(int j=0;j<rows;++j){                                   // smoothly, with the block's own edge repeated: as the coarse lists of pieces do it
                    int p0,p1,b;place(top+j,r0,r1,p0,p1,b);const uint8_t *p=small.data()+3*size_t(p0-r0)*over,*q=small.data()+3*size_t(p1-r0)*over;auto* out=in+size_t(j)*stride;
                    for(int i=0;i<w;++i){
                        int e0,e1,e;place(left+i,c0,c1,e0,e1,e);e0=3*(e0-x0);e1=3*(e1-x0);
                        for(int k=0;k<3;++k)*out++=uint8_t(((p[e0+k]*(d-e)+p[e1+k]*e)*(d-b)+(q[e0+k]*(d-e)+q[e1+k]*e)*b+d*d/2)/(d*d));
                    }
                }
            }
            for(int r=0;r<top-Y;++r)std::memcpy(to+size_t(r)*stride,in,stride);                    // the picture ends inside these blocks: its last row and column go on
            for(int r=bottom-Y;r<H;++r)std::memcpy(to+size_t(r)*stride,to+size_t(bottom-Y-1)*stride,stride);
        for(size_t k=0;k<block.size();++k){                               // each row of macroblocks to its place in its slice
            const auto& R=runs[bars[block[k]].run];const auto& s=o.slices[R.slice];const size_t row=48*size_t(s.w);const int base=int(16*R.x)-o.gx,ends=base+int(16*R.n);
            for(int x=left;x<right;){
                const int j=(x-base)/16,e=std::min(right,base+16*(j+1)),in_=x-base-16*j;const unsigned at=R.at+unsigned(j);auto* out=work[R.slice].rgb.data()+16*row*(at/s.w)+48*size_t(at%s.w);
                for(int r=0;r<16;++r)std::memcpy(out+size_t(r)*row+3*in_,to+(16*k+size_t(r))*stride+3*(x-left),3*size_t(e-x));
                x=e;
            }
            const auto edge=[&](int column,int from,int to_){              // columns outside the screen
                for(int x=from;x<to_;++x){const int j=(x-base)/16;const unsigned at=R.at+unsigned(j);auto* out=work[R.slice].rgb.data()+16*row*(at/s.w)+48*size_t(at%s.w)+3*(x-base-16*j);for(int r=0;r<16;++r)std::memcpy(out+size_t(r)*row,to+(16*k+size_t(r))*stride+3*column,3);}
            };
            if(left==0&&base<0)edge(0,std::max(base,-15),0);
            if(right==1920&&ends>1920)edge(w-1,1920,std::min(ends,base+16*((1919-base)/16+1)));
        }
    };
    #pragma omp parallel for schedule(dynamic,1)
    for(int i=0;i<int(blocks.size());++i){
        if(failed.load(std::memory_order_relaxed)||stop.load(std::memory_order_relaxed))continue;
        look();if(failed||stop)continue;
        try{
            const auto& block=blocks[i];const auto t=now();draw(block);const auto drawn=now();
            const int broad=bars[block[0]].to-bars[block[0]].from;
            if(broad>0){
                uint32_t none=0;first.compare_exchange_strong(none,std::max(1u,uint32_t(drawn-begun)));const double each=1000.*double(drawn-t)/(double(broad)*double(block.size()));      // ns a column of one row of macroblocks
                for(const unsigned k:block){const auto& b=bars[k];const auto& R=runs[b.run];const int base=int(16*R.x)-o.gx;for(int x=b.from;x<b.to;){const int j=(x-base)/16,e=std::min(b.to,base+16*(j+1));work[R.slice].cost[R.at+unsigned(j)]+=uint32_t(each*(e-x));x=e;}}
            }
            for(const unsigned k:block){
            const auto t1=now();const auto& a=runs[bars[k].run];
            auto& w=work[a.slice];if(w.left.fetch_sub(1,std::memory_order_acq_rel)!=1)continue;
            const auto& s=o.slices[a.slice];
            {auto e=pool.take(s.w,s.h,o.crf);auto& m=e->image();
             toYuv(w.rgb.data(),int(48*s.w),m.plane[0],m.i_stride[0],m.plane[1],m.i_stride[1],m.plane[2],m.i_stride[2],int(16*s.w),int(16*s.h));
             const uint8_t* p=nullptr;size_t n=0;e->code(o.crf,p,n);Head h=o.head;h.first=s.first;retitle(p,n,e->sets,h,w.nal);pool.give(std::move(e));}
            w.us=uint32_t(now()-t1);
            if(parcels[s.parcel].left.fetch_sub(1,std::memory_order_acq_rel)!=1)continue;
            unsigned from=0;for(unsigned p=0;p<s.parcel;++p)from+=o.parcels[p];
            const unsigned to=from+o.parcels[s.parcel];uint32_t drawing=0,coding=0;size_t bytes=0;std::vector<uint32_t> names,costs;
            for(unsigned k=from;k<to;++k){
                names.insert(names.end(),{o.slices[k].first,o.slices[k].w*o.slices[k].h,uint32_t(work[k].nal.size())});bytes+=work[k].nal.size();coding+=work[k].us;
                for(size_t j=begin[k];j<begin[k+1];++j){const auto& b=runs[j];for(unsigned z=0;z<b.n;){const unsigned n=std::min(b.n-z,4-(b.x+z)%4);uint64_t ns=0;for(unsigned q=0;q<n;++q)ns+=work[k].cost[b.at+z+q];const uint32_t us=uint32_t((ns+500)/1000);costs.push_back((b.x+z)|b.y<<8|n<<16);costs.push_back(us);drawing+=us;z+=n;}}
            }
            // The number of open parcels falls under the same lock that sends, so "last" is also the last on the wire.
            send([&](uint32_t since){
                std::vector<uint32_t> top={uint32_t(48+4*(names.size()+costs.size())+bytes),id,0x40000000u|answer,since,o.area,s.parcel,2u|1u<<8|(open.fetch_sub(1)==1?1u:0u),to-from,uint32_t(costs.size()/2),drawing,coding,first.load()};
                top.insert(top.end(),names.begin(),names.end());top.insert(top.end(),costs.begin(),costs.end());
                std::vector<uint8_t> all(4*top.size()+bytes);std::memcpy(all.data(),top.data(),4*top.size());size_t at=4*top.size();
                for(unsigned k=from;k<to;++k){std::memcpy(all.data()+at,work[k].nal.data(),work[k].nal.size());at+=work[k].nal.size();}
                return all;
            });
            }
        }catch(const std::exception& e){uint32_t none=0;if(stop.compare_exchange_strong(none,fault))std::fprintf(stderr,"CODER %s\n",e.what());}
    }
    return !open.load();
}
}
