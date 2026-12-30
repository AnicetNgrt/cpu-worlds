#include "../core.h"
#ifdef PERI_CIVIC
#include "solver-cache.hpp"
#endif
#include "../render/world-state.hpp"
#include "snapshot.inc"
#include "../render/planet-air.hpp"
#include "fronts81.inc"
#include "assets83.hpp"
#include "psky84.hpp"
extern "C" int peri_live_sky();
extern "C" const uint32_t* peri_live_annual(size_t*);
#include "field-ahead.hpp"
#include "../render/kestrel-state.hpp"
#include "../render/braid-track.hpp"
#include "../render/garden-band.hpp"
#include "../render/habitat-window.hpp"
#include <map>
#include <unordered_map>
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include "../render/film-glow.hpp"
#include <vector>
#include <thread>
#include <atomic>
#include <csignal>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <unistd.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <jpeglib.h>
#include <omp.h>
#include "reply.hpp"
#include "egress.hpp"
#include "memory-keeper.hpp"
#include "../render/retirement.hpp"
#ifdef PERI_NATIVE
#include "native.hpp"
#include "live-rattle.hpp"
#include "packed420.hpp"
#ifdef __linux__
#include "flight-memory.hpp"
#endif
#endif
#ifdef PERI_WEATHER
void renderBeamBegin(const Camera*,int);
#endif
using namespace std;
using Clock=chrono::steady_clock;
using Bytes=vector<uint8_t>;
static uint32_t us(Clock::time_point t){return chrono::duration_cast<chrono::microseconds>(Clock::now()-t).count();}
namespace glow_packet {
using peri_glow::Grid;
using peri_glow::Scope;
// In one synchronous Board::land/settle call the board may accept, ignore
// a late attempt, or reject it. Only its winning put() may publish light.
static thread_local const Grid* incoming=nullptr;
struct Landing {
    const Grid* prior;
    explicit Landing(const Grid& g):prior(incoming){incoming=&g;}
    ~Landing(){incoming=prior;}
    Landing(const Landing&)=delete;
};
static bool read(Grid& g,unsigned x,unsigned y,unsigned w,unsigned h,const uint8_t* src,size_t len,size_t pixels){
    return len==pixels||(len>pixels&&g.reset(x,y,w,h)&&g.decode(src+pixels,len-pixels));
}
static void suffix(Bytes& part,const Grid& light){
    if(light.empty())return;
    const auto before=Clock::now();
    const auto glow=light.encode();
    if(glow.empty())return;
    part.insert(part.end(),glow.begin(),glow.end());
    const uint32_t n=uint32_t(part.size());
    std::memcpy(part.data(),&n,4);
    uint32_t took;std::memcpy(&took,part.data()+12,4);
    took+=min(us(before),~took);std::memcpy(part.data()+12,&took,4);
}
// H.264 user_data_unregistered. Emulation prevention applies to all of
// the RBSP, never to the start code. Size counts unescaped payload bytes.
static void sei(Bytes& out,const Bytes& record){
    if(record.empty())return;
    static constexpr uint8_t uuid[]={0x50,0x45,0x52,0x49,0x47,0x4c,0x4f,0x57,0x80,0x31,0x53,0x45,0x31,0x48,0x44,0x52};
    out.insert(out.end(),{0,0,0,1,6});
    unsigned zeros=0;
    const auto rbsp=[&](uint8_t v){
        if(zeros==2&&v<=3){out.push_back(3);zeros=0;}
        out.push_back(v);zeros=v?0:zeros+1;
    };
    rbsp(5);
    size_t n=sizeof(uuid)+record.size();
    while(n>=255){rbsp(255);n-=255;}
    rbsp(uint8_t(n));
    for(auto b:uuid)rbsp(b);
    for(auto b:record)rbsp(b);
    rbsp(0x80);
}
// Each atlas rectangle is anchored at the camera origin, never in the
// stacked image. Leave AUD, SPS, PPS and any encoder SEI in their order.
static void attach(Bytes& video,const std::vector<Grid>& panels){
    Bytes extra;
    for(const auto& g:panels)if(!g.empty())sei(extra,g.encode());
    if(extra.empty())return;
    for(size_t i=2;i+1<video.size();++i){
        if(video[i]!=1||video[i-1]||video[i-2])continue;
        const unsigned kind=video[i+1]&31u;
        if(kind<1||kind>5)continue;
        const size_t start=i-(i>=3&&video[i-3]==0?3:2);
        video.insert(video.begin()+start,extra.begin(),extra.end());
        return;
    }
}
} // namespace glow_packet

constexpr uint32_t magic=0x31524850; // PHR1, little endian
struct Cmd {uint32_t magic,id,cams,tiles,quality,grain;};
struct Tile {uint32_t view,y,h;};
struct Report {uint32_t bytes,render,encode;};
static_assert(sizeof(Camera)==736 && offsetof(Camera,nearBody)==708 && offsetof(Camera,nearEye)==712);
static_assert(sizeof(Report)==12 && sizeof(Tile)==12 && sizeof(Cmd)==24);
struct alignas(64) Block {Bytes rgb,jpg; Report stat{}; int remaining=0; unsigned grain=0;};
#ifdef PERI_WEATHER
// For validated region jobs in one command only. Distinct near-eye residuals,
// time, ships, projection or geometry keep their own camera. Tile, reply and
// encoder identity stay indexed by the original job. No cross-frame reuse.
static inline void packCameras(vector<Camera>& views,vector<Tile>& tiles){
    if(views.size()<2||views.size()>4)return;
    unsigned map[4],n=0;
    for(unsigned i=0;i<views.size();i++){
        unsigned k=0;
        while(k<n&&std::memcmp(&views[i],&views[k],sizeof(Camera))!=0)++k;
        if(k==n){
            if(k!=i)views[k]=views[i];
            n++;
        }
        map[i]=k;
    }
    if(n==views.size())return;
    for(auto& t:tiles)t.view=map[t.view];
    views.resize(n);
}
#endif
// libjpeg's default memory destination repeatedly allocates and doubles its
// buffer. Keep the highest prior capacity per block across requests.
struct Sink {
    jpeg_destination_mgr mgr;
    Bytes* dest;
    static void start(j_compress_ptr c) {
        auto* s=reinterpret_cast<Sink*>(c->dest);
        auto& b=*s->dest;
        b.resize(max(b.capacity(),size_t(16384)));
        s->mgr.next_output_byte=b.data();
        s->mgr.free_in_buffer=b.size();
    }
    static boolean grow(j_compress_ptr c) {
        auto* s=reinterpret_cast<Sink*>(c->dest);
        auto& b=*s->dest;
        const auto n=b.size();
        b.resize(2*n);
        s->mgr.next_output_byte=b.data()+n;
        s->mgr.free_in_buffer=n;
        return TRUE;
    }
    static void finish(j_compress_ptr c) {
        auto* s=reinterpret_cast<Sink*>(c->dest);
        s->dest->resize(s->dest->size()-s->mgr.free_in_buffer);
    }
};
static void compress(Block& b,int width,int height,int quality){
    auto start=Clock::now();
    jpeg_compress_struct j{};
    jpeg_error_mgr err{};
    j.err=jpeg_std_error(&err);
    jpeg_create_compress(&j);
    Sink sink{};
    sink.dest=&b.jpg;
    sink.mgr.init_destination=Sink::start;
    sink.mgr.empty_output_buffer=Sink::grow;
    sink.mgr.term_destination=Sink::finish;
    j.dest=&sink.mgr;
    j.image_width=width;
    j.image_height=height;
    j.input_components=3;
    j.in_color_space=JCS_RGB;
    jpeg_set_defaults(&j);
    jpeg_set_quality(&j,quality,TRUE);
    // Independent MCU rows make JPEG scans composable without re-encoding.
    j.restart_in_rows=1;
    jpeg_start_compress(&j,TRUE);
    while(j.next_scanline<j.image_height){
        auto row=b.rgb.data()+j.next_scanline*3*width;
        jpeg_write_scanlines(&j,&row,1);
    }
    jpeg_finish_compress(&j);
    jpeg_destroy_compress(&j);
    b.stat.bytes=b.jpg.size();
    b.stat.encode=us(start);
}
#ifndef PERI_CODEC_TEST
#include "supply.hpp"
#include "work-grid.hpp"
#include "demand.hpp"
#include "share-bands.hpp"
#include "frame-state.hpp"
#include "coder.hpp"
#include <deque>
#include <fcntl.h>
#include <poll.h>
#if defined(PERI_COLUMNS) && defined(PERI_NATIVE)
// On the outer pressure grid at narrow apertures, adjacent detector
// blocks request common pressure columns. Separate their first visits by
// three intervening 32-row bands so other cores can finish those columns.
static bool pressureOrder(std::vector<work_grid::Task>& jobs,const Camera& c,
                          unsigned top,unsigned bottom,unsigned cores){
    static const bool enabled=[](){
        const auto* p=std::getenv("PERI_GRID_PHASE");
        return p&&p[0]=='1'&&!p[1];
    }();
    if(!enabled||cores<2||jobs.size()<4*cores||c.w!=1920||c.h!=1080||
       !(c.tanHalf>0.f&&c.tanHalf<.018f)||bottom-top<4*work_grid::Queue::dy)return false;
    constexpr int body=1;
    const bool local=c.nearBody==body;
    if(!local&&c.nearBody!=-16-body)return false;
    // Keep ordinary scheduling for observers in the atmosphere, limb
    // crossings and views facing away from the pressure shell.
    const auto& giant=world[body];
    const double x=local?c.nearEye[0]:double(c.pos.x)-giant.pos.x;
    const double y=local?c.nearEye[1]:double(c.pos.y)-giant.pos.y;
    const double z=local?c.nearEye[2]:double(c.pos.z)-giant.pos.z;
    const double r2=x*x+y*y+z*z;
    const double depth=-(x*c.forward.x+y*c.forward.y+z*c.forward.z);
    const double shell=giant.radius+.214;
    const double corner=std::hypot(double(c.w)/c.h,1.)*c.tanHalf;
    const double inside=shell-std::sqrt(r2)*corner;
    if(!(depth>0&&r2>shell*shell&&inside>0&&r2-depth*depth<inside*inside))return false;
    // The original task keys, rectangles and per-band publication
    // counts stay attached. Equal phases traverse a whole column.
    std::sort(jobs.begin(),jobs.end(),[](const auto& a,const auto& b){
        const auto p=(a.second/work_grid::Queue::dy)%4;
        const auto q=(b.second/work_grid::Queue::dy)%4;
        if(p!=q)return p<q;
        return a.x0==b.x0?a.second<b.second:a.x0<b.x0;
    });
    return true;
}
#endif
// Cumulative process time since command start. The last of a set of
// early replies is the service observation for the entire batch.
static uint64_t cpuMicros(){
    timespec t{};
    if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t))return 0;
    return uint64_t(t.tv_sec)*1000000+unsigned(t.tv_nsec)/1000;
}
struct PhaseReport {
    uint64_t monotonic;
    uint32_t cpu,setup,tasks,tag;
};
static_assert(sizeof(PhaseReport)==24);
static bool receive(SSL* s,void* p,int n){
    auto* out=(uint8_t*)p;
    while(n>0){int k=SSL_read(s,out,n);if(k<=0)return false;out+=k;n-=k;}
    return true;
}

// Diagnostic only. Called at the same serial boundary as field activation.
// Reflected IEEE CRC-32 of the entire accepted file, as in node:zlib.crc32.
namespace air87 {
struct Sum {
    uint32_t t[4][256]{};
    Sum(){
        for(unsigned i=0;i<256;i++){
            uint32_t x=i;
            for(auto& row:t){
                for(int bit=0;bit<8;bit++)x=(x>>1)^((0u-(x&1u))&0xedb88320u);
                row[i]=x;
            }
        }
    }
    uint32_t operator()(const std::vector<uint32_t>& data)const{
        uint32_t c=~0u;
        for(uint32_t x:data){
            x^=c;
            c=t[3][x&255]^t[2][(x>>8)&255]^t[1][(x>>16)&255]^t[0][x>>24];
        }
        return ~c;
    }
};
static uint32_t crc[2]{},epoch[2]{},mask=0,kind=0,seq=0,loads[2]{};
static std::atomic<unsigned> samples{0};
static void reset(){
    mask=seq=loads[0]=loads[1]=0;
    samples.store(0,std::memory_order_relaxed);
}
static void accept(unsigned i){
    static const Sum sum;
    const auto& f=atmosphere::fields[i];
    const unsigned before=f.past.empty()?0:crc[i];
    epoch[i]=f.active;
    mask|=1u<<i;
    if(++loads[i]>3){crc[i]=0;return;}
    crc[i]=sum(f.current);
    const unsigned k=i?atmosphere::radiant:atmosphere::boreal;
    std::fprintf(stderr,"AIR87 LOAD c%u v=%u prev=%u n=%zu/%zu crc=%08x/%08x tick=%u/%u t=%.9g inv=%.9g\n",
        i,f.active,f.previousActive,f.current.size(),f.past.size(),crc[i],before,
        f.current.size()>k?f.current[k]:0u,f.past.size()>k?f.past[k]:0u,f.start,f.inverse);
}
static void begin(unsigned q){
    kind=q;
    ++seq;
}
}
// Called from the scene after constructing the real Glacia Weather.
// Sample one tile per initial activation, plus the first Glacia tile and anomalies.
extern "C" void peri_air87_draw(const atmosphere::Field* fields,const Camera* c,
                                bool dynamic,float tau,bool flow,bool windOn,unsigned windSeq){
    using namespace air87;
    if(!seq)return;
    const auto& a=fields[0];
    const auto& b=fields[1];
    const double t=c->preciseTime();
    const float ta=a.preciseFraction(t),tb=b.preciseFraction(t);
    const auto& wind=synoptic::circulation;
    const bool bad=mask!=3||fields!=atmosphere::fields||!a.valid()||!b.valid()||
        a.active!=epoch[0]||b.active!=epoch[1]||!dynamic||ta!=tau||flow!=b.hasFlow();
    const bool wbad=!windOn||windSeq!=wind.current.header.sequence;
    const unsigned flag=(bad?1u:0u)|(wbad?2u:0u)|(c->nearBody==4?4u:0u)|
        ((!bad&&!wbad&&loads[0]<=3)?(8u<<loads[0]):0u);
    if(!flag||(samples.load(std::memory_order_relaxed)&flag)==flag||
       (samples.fetch_or(flag,std::memory_order_relaxed)&flag)==flag)return;
    std::fprintf(stderr,"AIR87 DRAW bad=%d wbad=%d kind=%u mask=%u body=%d v=%u/%u crc=%08x/%08x ice=%d flow=%d phase=%.9g/%.9g scene=%.9g wind=%u/%u scene3=%u on3=%d seed=%u phase3=%.9g S4=%u first3=%.9f second3=%.9f\n",
        int(bad),int(wbad),kind,mask,int(c->nearBody),a.active,b.active,crc[0],crc[1],int(dynamic),int(flow),ta,tb,tau,
        wind.current.header.sequence,wind.past.header.sequence,windSeq,int(windOn),wind.current.header.seed,wind.weight(t),
        synoptic::hydrometeors.current.header.sequence,wind.past.second,wind.current.second);
}
// Shared pieces (share.hpp, PERI_SHARE=1; without it nothing here acts). An order of kind 105 is an ordinary single region order (same state,
// camera and cut) followed by {count, rectangles}: draw these for the owner of the piece. Each goes back at once; the gateway passes it on.
static void work(SSL* s,int cores,SSL_CTX* context,const addrinfo* remote){
    const unsigned protocol=reply::revision(s);
    const bool optional=protocol>=2;
    std::unique_ptr<reply::Lane> companion;
    const int measureFd=SSL_get_fd(s);
    std::atomic<uint32_t> stripWay{0};      // the strip before: from coded to handed to the kernel, us
    supply::Meter clockShare;
    uint32_t hello[]={peri::retirement::hello(magic),uint32_t(cores)|0x40010000u};
    air87::reset();
    picture_state::State observed;
    kestrel::timeline.used=0;
#ifdef PERI_CIVIC
    worker_models::clear();
    hello[1]|=0x00020000u;
#endif
    braid::timeline.reset();
    hello[1]|=0x00080000u; // phased snapshots of sliding ice
    hello[1]|=0x00100000u; // time-stamped binary ephemerides
    egress::Route route;
#ifdef PERI_WEATHER
    hello[1]|=0x0c000000u;
#endif
#ifdef PERI_NATIVE
    hello[1]|=0xb0000000u; // native AVC, planar I420, independent regions
#ifdef PERI_COLUMNS
    hello[1]|=0x03000000u; // rectangular cuts and early batch replies
    hello[1]|=0x00800000u; // multiple non-adjacent cuts per coding surface
    hello[1]|=0x00400000u; // variable visible columns in a fixed AVC surface
    hello[1]|=0x00040000u; // compare shared RGB guard zones between camera samples
    if(route.configured())hello[1]|=egress::capable;
#endif
    NativePool lanes;
    NativeParams options[4];
    Lane* contexts[4]={};
#endif
    if(SSL_write(s,hello,sizeof(hello))!=sizeof(hello))return;
    if(share::enabled()&&reply::rows(s)){
        const auto mark=share::fingerprint();
        uint32_t card[8]={32,0,share::part|share::who,(cut::enabled()?2u:0u)|coder::can};std::memcpy(card+4,&mark,16);
        if(SSL_write(s,card,32)!=32)return;
    }
    vector<Block> out;
    vector<Camera> views;
    vector<Tile> tiles;
    vector<work_grid::Task> jobs;
    work_grid::Queue grid;
    work_grid::Demand demand;
    static const bool rectangles=[]{
        const char* p=std::getenv("PERI_WORK_GRID");
        return p&&p[0]=='1'&&!p[1];
    }();
    Bytes wire;
    Cmd q{};
    // A message about shared pieces, while drawing (from the reader) or later (from the loop below).
    std::vector<uint8_t> parcel;
    uint32_t glowTicket=0;
    std::vector<share::Rect> glowPlan; // only the uncoded index protocol lacks an absolute origin
    std::map<uint32_t,share::Assignment> assigned;       // by the number of the strip's order
    struct Spot {unsigned j,skip,wide,full,rows,top,tall;};     // number on the board; the part of the rectangle inside the strip
    struct {uint32_t id=0;std::unordered_map<uint32_t,Spot> at;bool half=false;} chart;       // half: this strip can take 4:2:0
    struct Half {unsigned x=0,y=0,w=0,h=0;std::vector<uint8_t> data;};
    std::vector<Half> halves;                            // rectangles that came as 4:2:0, by their number on the board, until their band is converted
    // The same for a 4:2:0 rectangle. Strips and rectangles begin and end on whole 8 rows and 16 columns, so no 2x2 block is ever cut.
    const auto trimHalf=[](const Spot& p,const uint8_t* data){
        std::vector<uint8_t> cut;cut.reserve(3*size_t(p.wide)*p.rows/2);
        for(unsigned k=0;k<3;++k){
            const unsigned d=k?2:1;const uint8_t* from=data+(k?size_t(p.full)*p.tall*(k+3)/4:0);
            for(unsigned r=0;r<p.rows/d;++r){const auto* row=from+size_t(p.top/d+r)*(p.full/d)+p.skip/d;cut.insert(cut.end(),row,row+p.wide/d);}
        }
        return cut;
    };
    // The inner part of a full rectangle.
    const auto trim=[](const Spot& p,const uint8_t* data){
        std::vector<uint8_t> cut(3*size_t(p.wide)*p.rows);
        for(unsigned r=0;r<p.rows;++r)memcpy(cut.data()+3*size_t(r)*p.wide,data+3*(size_t(p.top+r)*p.full+p.skip),3*p.wide);
        return cut;
    };
    // Cut (PERI_SHARE_CUT=1): the strip's rectangles by their number on the board; data = pixels of the picture before, for those that were not waited for.
    std::vector<cut::Kept> kept;std::function<void(unsigned)> showOld;
    const auto takeOld=[&](cut::Past& past,const cut::Turn& turn,unsigned j,std::vector<uint8_t>& was){
        if(j>=kept.size()||!share::board.wanted(j)||!past.piece(turn,kept[j].x,kept[j].y,kept[j].w,kept[j].h,was))return;
        share::board.carry(chart.id,j,[&](unsigned k){kept[k].data.swap(was);showOld(k);});
    };
    // Once no more than this many pixels of the strip are missing, it does not wait for its own ones either. Looked at whenever a rectangle is finished.
    std::atomic<uint32_t> letGo{0};
    struct InlineHelp {
        const uint32_t batch;
        std::atomic<bool> stopped{false};
    };
    const auto cutOwn=[&]{
        if(!letGo.load(std::memory_order_relaxed)||!contexts[0]||kept.empty())return;
        auto& past=contexts[0]->past;std::unique_lock l(past.gate,std::try_to_lock);if(!l||share::board.whole()||!past.id||!past.view.here(past.now))return;
        size_t area=0;std::vector<unsigned> own;for(unsigned j=0;j<kept.size();++j)if(share::board.missing(j)){own.push_back(j);area+=size_t(kept[j].w)*kept[j].h;}
        if(area>letGo)return;
        letGo=0;const cut::Turn turn(past.now,past.view);std::vector<uint8_t> was;for(const auto j:own)takeOld(past,turn,j,was);
    };
    auto shareMessage=[&](const Cmd& m,InlineHelp* inlineHelp=nullptr)->bool{
        if(m.tiles>share::largest)return false;
        parcel.resize(m.tiles);if(m.tiles&&!receive(s,parcel.data(),int(m.tiles)))return false;
        const uint32_t kind=m.grain&255u,ticket=m.grain>>8;
        const auto number=[&](size_t k){uint32_t v;memcpy(&v,parcel.data()+4*k,4);return v;};
        if(kind==share::want&&m.tiles==4){
            std::vector<uint32_t> list;share::board.spare(m.id,std::min(number(0),256u),unsigned(cores),list);
            std::vector<uint32_t> head={uint32_t(16+4*list.size()),m.id,share::part|ticket,uint32_t(share::board.usual())};
            head.insert(head.end(),list.begin(),list.end());
            return SSL_write(s,head.data(),int(4*head.size()))==int(4*head.size());
        }
        if(kind==share::assign){
            const size_t n=m.tiles/4;size_t at=0;if(m.tiles%4||n<5||n>40000)return false;
            share::Assignment a;a.patience=std::min(number(at++),60000u);
            const auto list=[&](std::vector<uint32_t>& to){if(at>=n)return false;const size_t k=number(at++);if(k>n-at)return false;for(size_t z=0;z<k;++z)to.push_back(number(at++));return true;};
            if(!list(a.own)||!list(a.away)||at>=n)return false;
            a.batch=number(at++);if(!list(a.units)||at!=n)return false;
            while(assigned.size()>=8)assigned.erase(assigned.begin());
            assigned[m.id]=std::move(a);return true;
        }
        // A strip with an assignment knows its rectangles by their codes. A full rectangle may lie across the strip's border: only the part inside is taken.
        if(kind==share::landed&&m.tiles>4&&chart.id==m.id&&(number(0)&share::coded)){
            const auto it=chart.at.find(number(0)&~share::halved);if(it==chart.at.end())return true;
            const auto& p=it->second;const auto* data=parcel.data()+4;
            const bool half=(number(0)&share::halved)!=0;
            const bool clipped=p.wide!=p.full||p.rows!=p.tall;
            if(half&&!chart.half)return true;
            const uint32_t raw=p.full*p.tall*(half?3u:6u)/2;
            if(!half&&clipped&&m.tiles-4==3*p.wide*p.rows){
                // An already-trimmed RGB fallback carries no light from the previous picture.
                share::board.land(m.id,p.j,data,m.tiles-4);return true;
            }
            share::Rect r;glow_packet::Grid light;
            if(!share::rect(number(0)&~share::halved,r)||
               !glow_packet::read(light,r.x,r.y,r.w,r.h,data,m.tiles-4,raw))return true;
            glow_packet::Landing winner(light);
            if(clipped){
                const auto cut=half?trimHalf(p,data):trim(p,data);
                share::board.land(m.id,p.j,cut.data(),uint32_t(cut.size()),half);
            }else share::board.land(m.id,p.j,data,raw,half);
            return true;
        }
        if(kind==share::cut){
            // CUT {2,0,0,0} ends only this assignment's outgoing work.
            if(m.tiles>=4 && number(0)==2){
                if(inlineHelp && inlineHelp->batch && m.id==inlineHelp->batch &&
                   ticket==0 && m.tiles==16 && !number(1) && !number(2) && !number(3))
                    inlineHelp->stopped=true;
                return true;
            }
            if(!cut::enabled()||m.tiles<16||m.tiles%4)return true;
            if(number(3)!=m.tiles/4-4||chart.id!=m.id||!contexts[0]||kept.empty())return true;
            auto& past=contexts[0]->past;std::lock_guard l(past.gate);
            if(share::board.whole()||!past.id||past.id!=number(1)||!past.view.here(past.now))return true;
            const cut::Turn turn(past.now,past.view);std::vector<uint8_t> was;
            for(size_t k=4;k<m.tiles/4;++k)if(const auto it=chart.at.find(number(k));it!=chart.at.end())takeOld(past,turn,it->second.j,was);
            if(number(0)&1u)letGo=number(2);
            return true;
        }
        if(kind==share::back&&m.tiles%4==0&&chart.id==m.id){std::vector<uint32_t> list;for(size_t k=0;k<m.tiles/4;++k)if(const auto it=chart.at.find(number(k));it!=chart.at.end())list.push_back(it->second.j);share::board.abandon(m.id,list);return true;}
        if(kind==share::landed&&m.tiles>4){
            const auto j=number(0);
            if(glowTicket!=m.id||j>=glowPlan.size())return true;
            const auto r=glowPlan[j];const uint32_t raw=3*r.w*r.h;
            glow_packet::Grid light;
            if(!glow_packet::read(light,r.x,r.y,r.w,r.h,parcel.data()+4,m.tiles-4,raw))return true;
            glow_packet::Landing winner(light);
            share::board.land(m.id,j,parcel.data()+4,raw);return true;
        }
        if(kind==share::back&&m.tiles%4==0){std::vector<uint32_t> list(m.tiles/4);if(m.tiles)memcpy(list.data(),parcel.data(),m.tiles);share::board.abandon(m.id,list);return true;}
        return kind==share::landed;
    };
    struct Area {uint32_t id;Camera eye;std::vector<uint32_t> words;Clock::time_point since;};
    std::deque<Area> areas;                              // orders to draw and code an area (coder.hpp), in the order they came
    // The rest of such a message. in work: the number of the order and of the area, and the flag that ends it. False: the connection is over.
    const auto areaMessage=[&](const Cmd& m,uint32_t id,uint32_t area,std::atomic<uint32_t>* stop){
        if(m.cams){
            if(!m.tiles||m.tiles>coder::most||areas.size()>=64)return false;
            Area a{m.id,{},std::vector<uint32_t>(m.tiles),{}};if(!receive(s,&a.eye,sizeof a.eye)||!receive(s,a.words.data(),int(4*a.words.size())))return false;
            a.since=Clock::now();areas.push_back(std::move(a));return true;
        }
        if(m.tiles%4||m.tiles>4096)return false;
        std::vector<uint32_t> list(m.tiles/4);if(m.tiles&&!receive(s,list.data(),int(m.tiles)))return false;
        const auto meant=[&](uint32_t n,uint32_t k){return n==m.id&&(list.empty()||std::find(list.begin(),list.end(),k)!=list.end());};
        if(stop&&meant(id,area))*stop=coder::dropped;
        for(auto a=areas.begin();a!=areas.end();){
            const uint32_t k=a->words.size()>1?a->words[1]:0;if(!meant(a->id,k)){++a;continue;}
            const auto r=coder::without(a->id,k,{coder::dropped,0},us(a->since));a=areas.erase(a);if(SSL_write(s,r.data(),int(r.size()))!=int(r.size()))return false;
        }
        return true;
    };
    Cmd held{};bool holding=false;                       // a foreign message met by the reader: the next one of this loop
    auto next=[&]{if(holding){q=held;holding=false;return true;}return receive(s,&q,sizeof(q));};
    while(!areas.empty()||next()){
        if(areas.empty()&&q.magic==magic&&q.quality==coder::order&&q.cams<=1){if(!areaMessage(q,0,0,nullptr))return;continue;}
        if(!areas.empty()){
            // An area that is drawn and coded here.
            const auto a=std::move(areas.front());areas.pop_front();coder::Order area;views.assign(1,a.eye);auto& eye=views[0];
            auto wrong=coder::read(a.words,area);if(!wrong.code&&(eye.w!=1920||eye.h!=1080||eye.count<0||eye.count>16))wrong={coder::value,uint32_t(a.words.size())};
            const auto old=[&]{return area.until&&us(a.since)/1000>=area.until;};if(!wrong.code&&old())wrong={coder::late,13};
            if(wrong.code){const auto m=coder::without(a.id,a.words.size()>1?a.words[1]:0,wrong,us(a.since));if(SSL_write(s,m.data(),int(m.size()))!=int(m.size()))return;continue;}
            air87::begin(coder::order);
            eye.w/=area.shrink;eye.h/=area.shrink;
#ifdef PERI_WEATHER
            static const bool beams=[]{const char* v="1";return !v||(v[0]=='1'&&!v[1]);}();
            renderBeamBegin(views.data(),beams?1:0);
#endif
            static coder::Pool pool;std::mutex line;std::atomic<bool> failed{false},deaf{holding};std::atomic<uint32_t> stop{0};      // line: reading and writing; deaf: a message of another kind waits, nothing behind it is read
            const bool whole=coder::run(area,a.id,pool,[&](int x,int y,int wide,int rows,uint8_t* to,int stride,const coder::Part& part){
                peri::colonies::Aperture all{};all.include({0,eye.w,0,eye.h});
                peri::colonies::workerFrame=all;peri::geo::gardenPieces={};peri::geo::gardenBand={part.first,part.last,part.left,part.right};
                renderStrided(eye,x,x+wide,y,y+rows,to,stride);
                peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
            },[](const uint8_t* from,int stride,uint8_t* y,int ys,uint8_t* u,int us,uint8_t* v,int vs,int wide,int rows){peri_live_convert(from,stride,y,ys,u,us,v,vs,wide,rows);},
            [&](const auto& message){std::lock_guard l(line);const auto m=message(us(a.since));if(!failed&&SSL_write(s,m.data(),int(m.size()))!=int(m.size()))failed=true;},
            []{return chrono::duration_cast<chrono::microseconds>(Clock::now().time_since_epoch()).count();},
            [&]{
                if(old()){uint32_t none=0;stop.compare_exchange_strong(none,coder::late);return;}
                if(deaf.load(std::memory_order_relaxed))return;
                std::unique_lock l(line,std::try_to_lock);if(!l||deaf||failed)return;
                for(;;){
                    pollfd p{SSL_get_fd(s),POLLIN,0};if(!SSL_pending(s)&&::poll(&p,1,0)<=0)return;
                    Cmd m;if(!receive(s,&m,sizeof m)){failed=true;return;}
                    if(m.magic==magic&&m.quality==coder::order&&m.cams<=1){if(!areaMessage(m,a.id,area.area,&stop)){failed=true;return;}continue;}
                    held=m;holding=true;deaf=true;return;
                }
            },failed,stop);
            if(failed)return;
            if(!whole){const auto m=coder::without(a.id,area.area,{stop.load(),0},us(a.since));if(SSL_write(s,m.data(),int(m.size()))!=int(m.size()))return;}
            continue;
        }
        // Zero-camera 105 carries a weather commit on this same stream.
        const bool aiding=q.cams&&share::enabled()&&q.quality==105;
        if(aiding)q.quality=103;
        if(optional&&q.magic==magic&&!q.cams&&!q.tiles&&!q.grain&&q.quality==0x41373254u){
            if(companion)companion->acknowledge(q.id);
            continue;
        }
        if(q.magic==magic&&!q.cams&&q.quality==share::word&&share::enabled()){
            if(!shareMessage(q))return;
            continue;
        }
        if(q.magic==magic&&!q.cams){
            // Ordered with camera jobs on this socket. All render threads
            // have finished reading the prior field at this point.
            if(q.quality==kestrel::command&&q.tiles==sizeof(kestrel::Record)){
                kestrel::Record sample;
                if(!receive(s,&sample,sizeof(sample))||!kestrel::timeline.insert(sample))return;
            }else if(q.quality==braid::command){
                void* dst=braid::timeline.prepare(q.id,q.grain,q.tiles);
                if(!dst||!receive(s,dst,q.tiles))return;
            }else if(q.quality==braid::command+1&&q.tiles==8&&!q.grain){
                double start;
                if(!receive(s,&start,8)||!braid::timeline.activate(q.id,start))return;
#ifdef PERI_CIVIC
            }else if(q.quality==worker_models::cached&&q.tiles==sizeof(worker_models::Commit)){
                worker_models::Commit command;
                if(!receive(s,&command,sizeof command)||!worker_models::apply(q.grain,q.id,command))return;
                observed.model(q.grain,picture_state::sample(command.session,q.id,command.crc,command.when),
                               command.reset!=0);
#endif
            }else if(q.quality==atmosphere::update){
                int channel=q.grain>>31;
                void* dst=atmosphere::fields[channel].receive(channel,q.id,q.grain&0x7fffffffu,q.tiles);
                if(!dst||!receive(s,dst,q.tiles))return;
            // ACL4. 106 with 12 bytes and grain 1 is also a three-area DROP.
            }else if(q.quality==0x344c4341u&&q.grain<2&&q.tiles==12){
                float t[3];
                if(!receive(s,t,12)||!atmosphere::fields[q.grain].load(q.grain,q.id,t[0],t[1],t[2]>0,field_ahead::read))return;
                air87::accept(q.grain);
                const auto& f=atmosphere::fields[q.grain];
                observed.field(q.grain,f.active,t[0],t[1],!f.past.empty());
                // A receipt on this socket follows activation of the named
                // CLV4 file. The sidecar only confirmed file delivery.
                const auto& fieldsNow=atmosphere::fields;
                const uint32_t ack[8]={32,0,share::part|0xfffffdu,0x344c4341u,
                    fieldsNow[0].active,uint32_t(fieldsNow[0].current.size()),
                    fieldsNow[1].active,uint32_t(fieldsNow[1].current.size())};
                if(SSL_write(s,ack,sizeof ack)!=int(sizeof ack))return;
            }else if(q.quality==atmosphere::commit&&q.grain<2&&q.tiles==8){
                float t[2];
                if(!receive(s,t,8)||!atmosphere::fields[q.grain].activate(q.grain,q.id,t[0],t[1]))return;
                air87::accept(q.grain);
                const auto& f=atmosphere::fields[q.grain];
                observed.field(q.grain,f.active,t[0],t[1],!f.past.empty());
            }else return;
            continue;
        }
        // 104 has the 103 camera and cut ABI, with one inline packed J420
        // plane set per rectangle. No detached, early or worker-side AVC.
        const bool rawRegion=q.quality==104;
        const bool region=q.quality==103||rawRegion;
        const bool remotePort=(q.grain&egress::flag)!=0;
        if(remotePort&&(q.quality!=103||!(hello[1]&egress::capable)))return;
        const unsigned packed=(q.grain&~egress::flag)>>16;
        const unsigned mode=optional&&q.quality==103&&(packed&0xfffu)==2?(packed>>12):0;
        if(mode>4||(rawRegion&&packed!=2))return;
#ifndef PERI_COLUMNS
        if(rawRegion)return;
#endif
        const unsigned policy=mode?2:packed;
        const bool meter=(q.grain&0x8000u)!=0;
        const bool stamped=(q.grain&0x4000u)!=0;
        if(stamped&&(protocol<3||!region))return;
        const bool guardedOrder=(q.grain&picture_state::flag)!=0;
        if(guardedOrder&&(!region||remotePort||q.tiles!=1||q.cams!=1))return;
        q.grain &= 0x1fff;
        if(q.magic!=magic||q.cams>16||!q.cams||q.tiles>1024||!q.tiles||q.grain<1||q.grain>2048||q.quality<1||q.quality>104)return;
        picture_state::State::Error refusal=picture_state::State::ok;
        const bool direct=q.quality==101||region;
        const bool planar=q.quality==102;
        views.resize(q.cams);
        tiles.resize(q.tiles);
        if(!receive(s,views.data(),views.size()*sizeof(Camera))||!receive(s,tiles.data(),tiles.size()*sizeof(Tile)))return;
        air87::begin(aiding?105u:q.quality);
        auto start=Clock::now();
        const auto initialCpu=stamped?cpuMicros():0;
        const unsigned trailer=stamped?sizeof(PhaseReport):0;
        const unsigned level=meter?clockShare.poll():supply::Meter::none;
        unsigned left[4]={},width[4]={},skipLeft[4]={},skipRight[4]={};
        struct Patch {uint32_t x,y,h;};
        Patch patches[4][8];
        unsigned counts[4]={},offset[4][8]={};
        std::atomic<bool> openFailed{false};
#ifdef PERI_NATIVE
        static const bool stageOpen=[](){
            const char* p=std::getenv("PERI_DEFER_ENCODERS");
            return p&&p[0]=='1'&&!p[1];
        }();
        const bool overlapOpen=stageOpen&&q.quality==103&&cores>=2&&(policy==2||policy==5);
        NativePool::Pending opening[4];
        size_t plane[4]={};
        if(direct){
            if(q.tiles>4||q.grain%2||!receive(s,options,q.tiles*sizeof(NativeParams)))return;
            if(guardedOrder){
                picture_state::Stamp ticket{};
                if(!receive(s,ticket.data(),sizeof ticket))return;
                const auto mark=share::fingerprint();
                picture_state::Identity identity{};
                static_assert(sizeof(Camera)==736 && sizeof(mark)==sizeof(identity));
                std::memcpy(identity.data(),&mark,sizeof mark);
                const auto when=views[0].preciseTime();
                refusal=observed.check(ticket,identity,&views[0],when);
                // The activation ledger alone cannot prove which endpoint the
                // renderer selected. Cross-check the concrete active buffers.
                if(!refusal)for(unsigned ch=0;ch<2;ch++){
                    const auto& f=atmosphere::fields[ch];
                    const auto& k=observed.weather[ch];
                    if(!f.valid()||f.active!=k.now||f.past.empty()!=(!k.before)||
                       picture_state::bits(f.start)!=k.start){
                        refusal=ch?picture_state::State::secondField:picture_state::State::firstField;
                        break;
                    }
                    const auto& a=synoptic::interval(3+ch);
                    const auto& v=observed.air[ch];
                    if(!a||a.current.header.sequence!=v.now[1]||a.current.second!=picture_state::when(v.now)||
                       a.past.header.sequence!=v.before[1]||
                       (v.before[1]&&a.past.second!=picture_state::when(v.before))){
                        refusal=ch?picture_state::State::rain:picture_state::State::wind;
                        break;
                    }
                }
                if(!refusal){
                    const auto got=spindle::sample(when);
                    const auto expected=observed.at(when);
                    if(!got||got.a->f.seq!=expected.before[1]||got.b->f.seq!=expected.now[1]||
                       got.a->when!=picture_state::when(expected.before)||got.b->when!=picture_state::when(expected.now))
                        refusal=picture_state::State::tether;
                }
            }

            for(unsigned k=0;k<q.tiles;k++){
                width[k]=1920;
#ifdef PERI_COLUMNS
                if(region){
                    const auto flags=tiles[k].view;
                    if(flags&0x80000000u){
                        // Outer pixels stay black. The active interval includes
                        // a real guard zone, never visible padding or old RGB.
                        if(flags&0x7f000000u)return;
                        skipLeft[k]=((flags>>8)&255u)*16;
                        skipRight[k]=((flags>>16)&255u)*16;
                    }else counts[k]=flags>>8;
                    tiles[k].view&=255;
                    if(counts[k]>8||counts[k]==1||(rawRegion&&counts[k]))return;
                }
                // High bits are reserved in the legacy row-only protocol.
                // Preserve both the camera ABI and the ordering of options.
                if(region&&(tiles[k].h>>12)){
                    left[k]=tiles[k].y>>12;
                    width[k]=tiles[k].h>>12;
                    tiles[k].y&=4095;tiles[k].h&=4095;
                    if(width[k]<32||width[k]>1920||left[k]+width[k]>2304||((left[k]|width[k])&15))return;
                }
                if(skipLeft[k]+skipRight[k]+32>width[k])return;
#endif
                const auto t=tiles[k];
                if(t.view>=views.size())return;
                const auto& camera=views[t.view];
                const bool normal=camera.w==1920&&camera.h==1080;
                const bool margin=region&&!counts[k]&&!skipLeft[k]&&!skipRight[k]&&
                    camera.w>1920&&camera.w<=2304&&camera.h>1080&&camera.h<=1336&&
                    (camera.w-1920)%96==0&&(camera.w-1920)/96==(camera.h-1080)/64&&
                    (camera.h-1080)%64==0&&width[k]<1920;
                if((!margin&&!normal)||left[k]+width[k]>unsigned(camera.w))return;
                if(q.quality==101&&(t.y||t.h!=1080))return;
                if(t.y>unsigned(camera.h)||t.h<32||t.h>1080||t.y+t.h>unsigned(camera.h)||((t.y|t.h)&1))return;
                if(counts[k]){
                    // Same width and origin in encoded memory, distinct
                    // world-space rays. Validate every span before writing.
                    if(t.y||left[k]||!receive(s,patches[k],int(sizeof(Patch)*counts[k])))return;
                    unsigned total=0;
                    for(unsigned j=0;j<counts[k];j++){
                        const auto r=patches[k][j];
                        if(r.x>1920-width[k]||r.x%16||r.y>1080||r.h<32||
                            r.h>1080-r.y||((r.y|r.h)&1))return;
                        offset[k][j]=total;
                        total+=r.h;
                    }
                    if(total!=t.h)return;
                }
                for(unsigned j=0;j<k;j++)if(options[k].stream==options[j].stream)return;
                if(!rawRegion&&!aiding&&!refusal)contexts[k]=lanes.get(options[k],t.h,width[k],overlapOpen?opening+k:nullptr);
            }
            if(rawRegion){
                // Reserve the final packet once. Every row producer owns
                // disjoint Y and chroma spans up to the optional trailer.
                size_t size=16+sizeof(Report)*q.tiles;
                for(unsigned k=0;k<q.tiles;++k){
                    plane[k]=size;
                    size+=width[k]*tiles[k].h*3/2;
                }
                wire.resize(size+trailer);
            }
        }
#else
        if(direct||planar)return;
#endif
        std::vector<uint32_t> errand;                    // the rectangles to draw for somebody else
        if(aiding){
            uint32_t n=0;
            if(!region||rawRegion||remotePort||mode||q.tiles!=1||counts[0]||!receive(s,&n,4)||!n||n>8192)return;
            errand.resize(n);if(!receive(s,errand.data(),int(4*n)))return;
        }
        if(guardedOrder&&refusal){
            // Drain the variable-length helper list first. No encoder session
            // has been opened, and no work has been offered to another thread.
            assigned.erase(q.id);
            const uint32_t reply[4]={16,q.id,picture_state::refusal,uint32_t(refusal)};
            if(SSL_write(s,reply,sizeof reply)!=int(sizeof reply))return;
            continue;
        }
        const bool codes=!errand.empty()&&(errand[0]&share::coded);
        if(!codes&&errand.size()>256)return;
        share::Assignment task;bool given=false;             // what the gateway assigned for this order
        if(const auto it=assigned.find(q.id);!aiding&&it!=assigned.end()){task=std::move(it->second);assigned.erase(it);given=true;}
        chart.id=0;chart.at.clear();kept.clear();halves.clear();const bool asked=given;
        if(remotePort&&!route.read(q.tiles,[&](void* p,unsigned n){return receive(s,p,n);}))return;
#ifdef PERI_WEATHER
        static const bool cacheEnabled=[]{
            const char* v="1";
            return !v||(v[0]=='1'&&!v[1]);
        }();
        // For the 5 x 7 near-field integrator. Each four-row
        // seed touches a distinct set of four neighboring beam rows.
        // Consume the intervening rows afterward in the same dynamic
        // queue. No barrier, waiting on writers or changed pixel math.
        static const bool seedOrder=[]{
            const char* v=std::getenv("PERI_BEAM_ORDER");
            return !v||(v[0]=='7'&&!v[1]);
        }();
        const bool shareBeams=cacheEnabled&&direct;
        static const bool packBeams=[]{
            const char* v="1";
            return !v||(v[0]=='1'&&!v[1]);
        }();
        // Each transfer bank belongs to a camera, independent of
        // distance. Fold byte-identical views before reserving banks.
        // The near-light four-row seed schedule below is unchanged.
        if(packBeams&&seedOrder&&shareBeams&&region&&q.grain==8&&(policy==2||policy==5)&&
           views.size()>1&&views.size()<=4&&
           std::all_of(views.begin(),views.end(),[](const Camera& c){
               return c.w==1920&&c.h==1080;
           }))packCameras(views,tiles);
        renderBeamBegin(views.data(),shareBeams?int(views.size()):0);
#endif
        out.resize(q.tiles);
        jobs.clear();
        grid.reset();
        demand.reset();
        peri::colonies::Aperture projections[16]{};
        size_t pixels=0;
        // A fresh light grid per real source rectangle, even for an atlas.
        // Old CUT pixels never carry the previous frame's light across a turn.
        std::vector<glow_packet::Grid> stripGlow[4];
        const bool collectGlow=direct&&!rawRegion&&!aiding;
        for(int i=0;i<int(q.tiles);i++){
            auto t=tiles[i];
            if(t.view>=views.size())return;
            auto& c=views[t.view];
            if(c.count<0||c.count>16||c.w<8||c.w>4096||c.w%8||c.h<1||c.h>2304||t.h>2304||!t.h||t.y>=uint32_t(c.h)||t.y+t.h>uint32_t(c.h))return;
            const unsigned row=direct?width[i]:unsigned(c.w);
            pixels+=row*t.h;
            if(pixels>48000000)return;
            out[i].rgb.resize(row*t.h*3);
            if(planar){
                if(c.w!=1920||c.h!=1080||((q.grain|t.y|t.h)&1))return;
                out[i].jpg.resize(size_t(c.w)*t.h*3/2);
            }
            out[i].stat={};
            const auto first=jobs.size();
            const unsigned np=direct?counts[i]:0;
            auto& field=projections[t.view];
            if(np){
                for(unsigned j=0;j<np;j++){
                    const auto p=patches[i][j];
                    field.include({int(p.x),int(p.x+row),int(p.y),int(p.y+p.h)});
                    if(collectGlow)stripGlow[i].emplace_back(p.x,p.y,row,p.h);
                }
            }else{
                unsigned x=direct?left[i]:0;
                field.include({int(x),int(x+row),int(t.y),int(t.y+t.h)});
                if(collectGlow)stripGlow[i].emplace_back(x,t.y,row,t.h);
            }
            out[i].grain=q.grain;
#ifdef PERI_WEATHER
            if(!given&&seedOrder&&shareBeams&&region&&(policy==2||policy==5)&&
               !np&&q.grain==8&&t.h>=224&&t.view<2&&c.w==1920&&c.h==1080&&
               c.nearBody==1&&atmosphere::fields[1].valid()){
                const auto* p=c.nearEye;
                const double r2=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];
                if(r2>=15.8*15.8&&r2<=16.5*16.5)out[i].grain=4;
            }
            if(out[i].grain!=q.grain){
                for(unsigned pass=0;pass<2;pass++)
                    for(unsigned s=0;s<t.h;s+=4)
                        if(((t.y+s)%28<4)==(pass==0))jobs.emplace_back(i,s);
            }else
#endif
            if(np){
                for(unsigned j=0;j<np;j++)
                    for(unsigned s=0;s<patches[i][j].h;s+=q.grain)jobs.emplace_back(i,(j<<16)|s);
            }
#if defined(PERI_COLUMNS) && defined(PERI_NATIVE)
            else if(given&&!i&&share::enabled()&&rectangles&&direct&&region&&!rawRegion&&(policy==2||policy==5)&&!mode&&!remotePort&&q.grain==8&&q.tiles==1&&
                    !skipLeft[i]&&!skipRight[i]&&!t.view&&views.size()==1&&c.w==1920&&c.h==1080&&!(t.y%8)&&!(t.h%8)&&t.h>=64&&[&]{
                        // The rectangles of the assignment, if they cover the strip exactly once; else it draws as if there were none.
                        std::vector<work_grid::Task> list;std::vector<Spot> spots;std::vector<uint32_t> names;std::vector<uint8_t> cell(size_t(row/16)*((t.h+7)/8),0);size_t area=0;
                        for(const auto* from:{&task.own,&task.away})for(const uint32_t code:*from){
                            share::Rect r;if(!share::rect(code,r))return false;
                            const unsigned x0=std::max(r.x,left[i]),x1=min(r.x+r.w,left[i]+row),y0=std::max(r.y,unsigned(t.y)),y1=min(r.y+r.h,unsigned(t.y+t.h));if(x0>=x1||y0>=y1)return false;
                            for(unsigned y=(y0-t.y)/8;y*8<y1-t.y;++y)for(unsigned x=(x0-left[i])/16;x*16<x1-left[i];++x)if(cell[y*(row/16)+x]++)return false;
                            work_grid::Task a(i,int(y0-t.y));a.x0=x0;a.x1=x1;a.height=y1-y0;a.band=(y0-t.y)/32;a.key=unsigned(list.size());
                            list.push_back(a);names.push_back(code);spots.push_back({0,x0-r.x,x1-x0,r.w,y1-y0,y0-r.y,r.h});area+=size_t(x1-x0)*(y1-y0);
                        }
                        if(list.size()<8||area!=size_t(row)*t.h)return false;
                        grid.pending.assign((t.h+31)/32,0);for(const auto& a:list)for(unsigned b=a.band;b*32<unsigned(a.second)+a.height;++b)++grid.pending[b];      // a strip that starts inside a row of 32: one rectangle can touch two bands
                        // Their numbers on the board: by place, as `plan` below is sorted.
                        std::vector<unsigned> by(list.size());for(unsigned k=0;k<by.size();++k)by[k]=k;
                        std::sort(by.begin(),by.end(),[&](unsigned a,unsigned b){return list[a].second!=list[b].second?list[a].second<list[b].second:list[a].x0<list[b].x0;});
                        for(unsigned k=0;k<by.size();++k){spots[by[k]].j=k;chart.at[names[by[k]]]=spots[by[k]];}
                        for(auto& v:task.own)v=chart.at[v].j;
                        chart.half=!(options[i].reset&2u);chart.id=q.id;jobs.insert(jobs.end(),list.begin(),list.end());return true;
                    }()){}
            else if(rectangles&&direct&&region&&(policy==2||policy==5)&&q.grain==8&&
                    grid.append(jobs,i,left[i]+skipLeft[i],left[i]+row-skipRight[i],t.h,cores)){
                // The inputs and full projection remain common to every
                // task. Only the ordering and extent of work change.
                if(q.tiles==1&&!demand.arrange(jobs,c,left[i]+skipLeft[i],left[i]+row-skipRight[i],
                                                    t.y,t.y+t.h,cores))
                    pressureOrder(jobs,c,t.y,t.y+t.h,cores);
                if(q.tiles==1&&work_grid::Queue::fine()){grid.split(jobs,first,t.h);demand.parts();}
            }
#endif
            else for(unsigned s=0;s<t.h;s+=q.grain)jobs.emplace_back(i,s);
            out[i].remaining=int(jobs.size()-first);
        }
        // The gateway can include the same camera once per assigned
        // cut. Share the union of those projections only within this batch.
        for(unsigned i=0;i<views.size();i++)for(unsigned j=0;j<i;j++)
            if(std::memcmp(&views[i],&views[j],sizeof(Camera))==0){
                projections[j].include(projections[i]);
                projections[i]=projections[j];
            }
        auto encode=[&](int i){
            if(meter&&i==0)out[0].stat.render=supply::report(out[0].stat.render,level);
#ifdef PERI_NATIVE
            if(rawRegion||planar){
                out[i].stat.bytes=rawRegion?width[i]*tiles[i].h*3/2:out[i].jpg.size();
                if(rawRegion&&(options[i].reset&packed420::request)&&packed420::available()&&
                   width[i]<=1920&&tiles[i].h<=1080){
                    const auto before=Clock::now();
                    auto& b=out[i];
                    b.jpg.resize(packed420::bound(b.stat.bytes));
                    const unsigned n=packed420::pack(wire.data()+plane[i],b.jpg.data(),width[i],tiles[i].h);
                    if(n<b.stat.bytes){
                        b.stat.bytes=n;
                        b.stat.encode=packed420::flag|std::min(us(before),0x3fffffffu);
                    }
                }
                return;
            }
            if(direct){
                auto before=Clock::now();
                bool key=contexts[i]->encode(options[i].reset&1u,out[i].jpg);
                glow_packet::attach(out[i].jpg,stripGlow[i]);
                if(cut::enabled()){std::lock_guard l(contexts[i]->past.gate);contexts[i]->past.id=0;}      // a strip drawn with rectangles by name says so itself, below
                out[i].stat.bytes=out[i].jpg.size();
                uint32_t extra=0;
                if(options[i].reset&2u){
                    const auto grade=contexts[i]->boundary.measure(out[i].rgb.data(),width[i],tiles[i].h,key);
                    extra=0x40000000u|(grade<<22);
                }else contexts[i]->boundary.forget();
                out[i].stat.encode=min<uint32_t>(us(before),extra?0x003fffffu:0x3fffffffu)|extra|(key?0x80000000u:0);
                return;
            }
#endif
            compress(out[i],views[tiles[i].view].w,tiles[i].h,q.quality);
        };
#ifdef PERI_NATIVE
        auto convert=[&](int i,uint8_t* src,unsigned dy,unsigned rows){
            if(!rawRegion){contexts[i]->convert(src,dy,rows);return;}
            const unsigned w=width[i],n=w*tiles[i].h;
            auto y=wire.data()+plane[i],u=y+n,v=u+n/4;
            peri_live_convert(src,3*w,y+dy*w,w,u+dy*w/4,w/2,v+dy*w/4,w/2,w,rows);
        };
#endif
        auto draw=[&](int i,unsigned dy,unsigned height){
            auto t=tiles[i];
            auto& c=views[t.view];
            auto before=Clock::now();
            unsigned x0=direct?left[i]:0,base=0;
            glow_packet::Scope bindLight(collectGlow?&stripGlow[i][counts[i]?dy>>16:0]:nullptr);
            if(direct&&counts[i]){
                const unsigned k=dy>>16;
                dy&=65535;
                const auto patch=patches[i][k];
                x0=patch.x;t.y=patch.y;t.h=patch.h;
                base=offset[i][k];
            }
            const unsigned stride=direct?width[i]:unsigned(c.w);
            peri::colonies::workerFrame=projections[t.view];
            peri::geo::gardenPieces={};peri::geo::gardenBand={int(t.y),int(t.y+t.h),int(x0),int(x0+stride)};
            auto* dst=out[i].rgb.data()+(base+dy)*stride*3;
#ifdef PERI_COLUMNS
            if(direct&&(skipLeft[i]||skipRight[i])){
                const unsigned start=skipLeft[i],end=stride-skipRight[i];
                const unsigned rows=min(t.h-dy,height);
                for(unsigned j=0;j<rows;++j){
                    auto row=dst+j*stride*3;
                    std::memset(row,0,start*3);
                    std::memset(row+end*3,0,(stride-end)*3);
                }
                renderStrided(c,x0+start,x0+end,t.y+dy,t.y+dy+rows,dst+start*3,stride);
            }else if(direct&&stride!=unsigned(c.w))
                renderWindow(c,x0,x0+stride,t.y+dy,t.y+min(t.h,dy+height),dst);
            else
#endif
                render(c,t.y+dy,t.y+min(t.h,dy+height),dst);
            peri::geo::gardenPieces={};peri::geo::gardenBand={};
            peri::colonies::workerFrame={};
#ifdef PERI_NATIVE
            if(direct)convert(i,dst,base+dy,min(t.h-dy,height));
            if(planar){
                auto y=out[i].jpg.data(),u=y+c.w*t.h,v=u+c.w*t.h/4;
                peri_live_convert(out[i].rgb.data()+dy*c.w*3,c.w*3,y+dy*c.w,c.w,
                    u+dy*c.w/4,c.w/2,v+dy*c.w/4,c.w/2,c.w,min(t.h-dy,height));
            }
#endif
            auto duration=us(before);
            __atomic_fetch_add(&out[i].stat.render,duration,__ATOMIC_RELAXED);
        };
        const unsigned renderTasks=unsigned(jobs.size());
#ifdef PERI_NATIVE
        // A newly opened encoder is one more producer. Enqueue it first
        // and publish it through the same release counter as the last RGB
        // writer. The other threads immediately begin ordinary pixel work.
        if(overlapOpen)for(int i=int(q.tiles)-1;i>=0;i--)if(opening[i].needed){
            jobs.emplace(jobs.begin(),i,-1);
            ++out[i].remaining;
        }
#endif
        auto rowsDone=[&](int i,const work_grid::Task& task){
#if defined(PERI_COLUMNS) && defined(PERI_NATIVE)
            const unsigned dy=task.second,stride=width[i],band=dy-dy%work_grid::Queue::dy;
            const unsigned count=min(tiles[i].h-band,work_grid::Queue::dy);
            auto* start=out[i].rgb.data()+band*stride*3;
            if(skipLeft[i]||skipRight[i])for(unsigned j=0;j<count;j++){
                auto* row=start+j*stride*3;
                memset(row,0,skipLeft[i]*3);
                memset(row+(stride-skipRight[i])*3,0,skipRight[i]*3);
            }
            convert(i,start,band,count);
            // Rectangles that were not waited for. All that touch this band are settled by now; the others are not looked into.
            if(!i)for(const auto& b:kept){const unsigned y0=std::max(b.y,band),y1=min(b.y+b.h,band+count);if(y0<y1&&!b.data.empty())contexts[0]->putOld(b,y0,y1);}
            // Rectangles that came as 4:2:0 go in after it. All that touch this band have landed by now; the others are not looked into.
            if(!i)for(const auto& b:halves){
                const unsigned y0=std::max(b.y,band),y1=min(b.y+b.h,band+count);if(y0>=y1||b.data.empty())continue;
                const auto* p=b.data.data();const size_t n=size_t(b.w)*b.h;const unsigned from=y0-b.y;
                contexts[0]->place(p+size_t(from)*b.w,p+n+size_t(from/2)*(b.w/2),p+n+n/4+size_t(from/2)*(b.w/2),b.w,b.x,y0,y1-y0);
            }
#endif
        };
        // A finished rectangle: publish every band of 32 rows it was the last one for.
        const auto publish=[&](int i,const work_grid::Task& a){
            if(chart.at.empty()||a.second<0){if(grid.ready(a))rowsDone(i,a);return;}
            for(unsigned b=a.band;b*32<unsigned(a.second)+a.height;++b){work_grid::Task whole=a;whole.band=b;whole.second=int(b*32);if(grid.ready(whole))rowsDone(i,whole);}
        };
        // One rectangle for all this process draws of a picture: its own pieces and those for others.
        // Plants, animals and haze are then made once. `tight` goes round the pieces known when the order begins.
        // Any other piece, such as one a helper did not bring in time, sees the whole picture: two sets at most.
        peri::colonies::Aperture tight{};bool framed=false;
        const auto shown=std::make_shared<std::vector<peri::geo::GardenBand>>();      // these pieces one by one, for the garden
        // A second order for the same picture takes the first one's rectangle if that holds its pieces, else the whole picture.
        const auto common=[](const Camera& c,peri::colonies::Aperture want){
            // Whole blocks of trees and plots of plants: the edge cuts none.
            want={want.x0&~127,std::min(int(c.w),(want.x1+127)&~127),want.y0&~63,std::min(int(c.h),(want.y1+63)&~63)};
            struct Known {Camera view{};peri::colonies::Aperture area{};};
            static std::mutex gate;static Known known[4];static unsigned turn=0;
            std::lock_guard<std::mutex> l(gate);
            for(auto& k:known)if(k.area.valid()&&std::memcmp(&k.view,&c,sizeof(Camera))==0){
                if(!k.area.contains(want))k.area={0,int(c.w),0,int(c.h)};
                return k.area;
            }
            auto& k=known[turn++&3];std::memcpy(&k.view,&c,sizeof(Camera));k.area=want;return want;
        };
        const auto bindFrame=[](const peri::colonies::Aperture& f,std::shared_ptr<const std::vector<peri::geo::GardenBand>> list){
            peri::colonies::workerFrame=f;peri::geo::gardenBand={f.y0,f.y1,f.x0,f.x1};peri::geo::gardenPieces={peri::geo::gardenBand,std::move(list)};
        };
        const auto frameAt=[&](unsigned view,const peri::colonies::Aperture& piece,const peri::geo::GardenBand& strip){
            if(framed){if(tight.contains(piece))bindFrame(tight,shown);else bindFrame({0,1920,0,1080},{});return;}
            peri::colonies::workerFrame=projections[view];peri::geo::gardenPieces={};peri::geo::gardenBand=strip;
        };
        auto dispatch=[&](const work_grid::Task& task){
#ifdef PERI_NATIVE
            if(task.second<0){
                const int i=task.first;
                if(!opening[i].begin(*contexts[i]))openFailed.store(true,std::memory_order_relaxed);
                return;
            }
#endif
            const int i=task.first;
            const unsigned dy=task.second;
#if defined(PERI_COLUMNS) && defined(PERI_NATIVE)
            if(task.x1){
                const auto before=Clock::now();
                const auto& t=tiles[i];
                const auto& c=views[t.view];
                const unsigned stride=width[i],x0=left[i];
                const unsigned rows=min(t.h-dy,task.height);
                auto* dst=out[i].rgb.data()+dy*stride*3;
                frameAt(t.view,{int(task.x0),int(task.x1),int(t.y+dy),int(t.y+dy+rows)},{int(t.y),int(t.y+t.h),int(x0),int(x0+stride)});
                {glow_packet::Scope bindLight(collectGlow?&stripGlow[i][0]:nullptr);
                 renderStrided(c,task.x0,task.x1,t.y+dy,t.y+dy+rows,dst+(task.x0-x0)*3,stride);}
                peri::geo::gardenPieces={};peri::geo::gardenBand={};
                peri::colonies::workerFrame={};
                // The final writer acquires every RGB span. Convert full
                // rows so the chroma filter and its edge behavior stay
                // identical to the existing native path.
                publish(i,task);
                const auto drawn=us(before);
                demand.record(task,drawn);
                __atomic_fetch_add(&out[i].stat.render,drawn,__ATOMIC_RELAXED);
                return;
            }
#endif
            draw(i,dy,out[i].grain);
        };
        const uint32_t setup=stamped?us(start):0;
        auto stamp=[&](){
            const auto used=cpuMicros();
            const auto elapsed=chrono::duration_cast<chrono::microseconds>(start.time_since_epoch());
            const uint32_t cpu=initialCpu&&used>=initialCpu?
                uint32_t(std::min<uint64_t>(0xfffffffeu,used-initialCpu)):0xffffffffu;
            const PhaseReport sample{uint64_t(elapsed.count()),cpu,setup,renderTasks,0x33525050u};
            memcpy(wire.data()+wire.size()-sizeof(sample),&sample,sizeof(sample));
        };
#if defined(PERI_COLUMNS) && defined(PERI_NATIVE)
        // One piece, several machines. Only pieces cut into whole rectangles; the opening of an encoder stays with the owner.
        const bool shareable=share::enabled()&&region&&!rawRegion&&q.tiles==1&&!counts[0]&&(policy==2||policy==5)&&
           
            std::all_of(jobs.begin(),jobs.end(),[](const work_grid::Task& a){return a.second<0||a.x1;});
        if(chart.at.empty())given=false;
        // One rectangle of the whole picture, wherever this order's own region lies.
        const auto paint=[&](const share::Rect& r,uint8_t* dst,const std::function<bool()>& stop){
            const peri::colonies::Aperture piece{int(r.x),int(r.x+r.w),int(r.y),int(r.y+r.h)};
            if(framed&&tight.contains(piece))bindFrame(tight,shown);else bindFrame({0,1920,0,1080},{});
            for(unsigned y=0;y<r.h&&(!y||!stop());y+=8)renderStrided(views[tiles[0].view],r.x,r.x+r.w,r.y+y,r.y+min(r.h,y+8),dst+3*size_t(y)*r.w,r.w);
            peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
        };
        // PERI_SHARE_HALF: a finished message {head, RGB} becomes {head, 4:2:0}. The conversion only looks inside 2x2 blocks, so a rectangle alone gives the bytes of the whole band.
        const bool slims=share::half()&&direct&&region&&!rawRegion&&!(options[0].reset&2u);
        const auto slim=[&](std::vector<uint8_t>& data,const share::Rect& r){
            if(!slims)return;
            const size_t n=size_t(r.w)*r.h;std::vector<uint8_t> half(16+n*3/2);auto* y=half.data()+16;
            peri_live_convert(data.data()+16,3*r.w,y,r.w,y+n,r.w/2,y+n+n/4,r.w/2,r.w,r.h);
            uint32_t head[4];memcpy(head,data.data(),16);head[0]=uint32_t(half.size());head[2]|=share::halved;memcpy(half.data(),head,16);data.swap(half);
        };
        const auto rowsOf=[&](const work_grid::Task& a){return min(tiles[0].h-unsigned(a.second),a.height);};
        const auto sizeOf=[&](const work_grid::Task& a){return uint32_t((a.x1-a.x0)*rowsOf(a)*3);};
        // The number of a rectangle must mean the same on both machines, whatever order each one draws in: sort by place.
        std::vector<work_grid::Task> plan;
        if(shareable){
            for(const auto& a:jobs)if(a.second>=0)plan.push_back(a);
            std::sort(plan.begin(),plan.end(),[](auto& a,auto& b){return a.second!=b.second?a.second<b.second:a.x0<b.x0;});
        }
        if(aiding){
            unsigned sent=0;
            if(codes&&views[tiles[0].view].w==1920&&views[tiles[0].view].h==1080){
                // Rectangles that carry their own size, dearest first. Finished ones leave together: whoever comes to the connection takes along what the others have ready.
                std::atomic<bool> stop{false};std::mutex box;std::vector<uint8_t> ready;bool writing=false;std::atomic<unsigned> done{0};      // box guards ready and writing
                const auto called=[&]{pollfd p{SSL_get_fd(s),POLLIN,0};if(::poll(&p,1,0)>0)stop=true;return stop.load(std::memory_order_relaxed);};
                if(SSL_pending(s))stop=true;
                // wide, high: cells of 32 x 8; next: the first one nobody has; left: how many are not drawn yet; open: data is there
                struct Shared {glow_packet::Grid glow;share::Rect r;unsigned code=0,wide=0,all=0,height=8;std::vector<uint8_t> data;std::atomic<unsigned> next{0},left{0};std::atomic<uint32_t> took{0};std::atomic<bool> open{false};std::atomic<uint32_t> cell{~0u};};
                unsigned countCells=0;
                for(auto code:errand){
                    share::Rect r;
                    if(share::rect(code,r))countCells+=(r.w/32)*((r.h+7)/8);
                }
                const bool shortList=countCells<unsigned(omp_get_max_threads());
                std::vector<Shared> piece(errand.size());std::atomic<unsigned> taken{0},begun{0};std::atomic<int> idle{0};      // begun: pieces whose cells can be had; idle: threads that found nothing more to begin
                const auto finish=[&](Shared& w){
                    auto data=std::move(w.data);const auto r=w.r;
                    const uint32_t head[]={uint32_t(data.size()),q.id,share::part|w.code,w.took.load()};memcpy(data.data(),head,16);slim(data,r);
                    glow_packet::suffix(data,w.glow);w.glow={};
                    // On the list; if nobody writes, this thread does, until the list is empty. Looking at the list and letting go is one step under the lock: what comes later finds writing=false.
                    {std::lock_guard l(box);ready.insert(ready.end(),data.begin(),data.end());++done;if(writing)return;writing=true;}
                    for(std::vector<uint8_t> now;;){
                        now.clear();{std::lock_guard l(box);if(ready.empty()){writing=false;break;}now.swap(ready);}
                        if(SSL_write(s,now.data(),int(now.size()))!=int(now.size())){stop=true;std::lock_guard l(box);writing=false;break;}
                        if(SSL_pending(s))stop=true;
                    }
                };
                // The next cells of a piece: one if it is the first, if a cell takes over 20 ms, or if somebody is idle and it takes over 2.5 ms; else up to the end of the row. False: nobody has to begin any more.
                peri::colonies::Aperture around{};const auto listed=std::make_shared<std::vector<peri::geo::GardenBand>>();
                for(const auto code:errand){share::Rect r;if(share::rect(code,r)){around.include({int(r.x),int(r.x+r.w),int(r.y),int(r.y+r.h)});listed->push_back({int(r.y),int(r.y+r.h),int(r.x),int(r.x+r.w)});}}
                if(around.valid())around=common(views[tiles[0].view],around);
                const auto step=[&](Shared& w){
                    unsigned n=w.next.load(),m;
                    do{if(n>=w.all)return false;m=w.cell.load(std::memory_order_relaxed)>(idle.load(std::memory_order_relaxed)?2500u:20000u)?1:w.wide-n%w.wide;}while(!w.next.compare_exchange_weak(n,n+m));
                    if(called())return false;
                    const auto before=Clock::now();const unsigned x=32*(n%w.wide),y=w.height*(n/w.wide);
                    bindFrame(around,listed);
                    {glow_packet::Scope bindLight(w.glow);
                     renderStrided(views[tiles[0].view],w.r.x+x,w.r.x+x+32*m,w.r.y+y,w.r.y+min(w.r.h,y+w.height),w.data.data()+16+3*(size_t(y)*w.r.w+x),w.r.w);}
                    peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
                    const uint32_t t=us(before);w.took+=t;w.cell.store(t/m,std::memory_order_relaxed);
                    if(w.left.fetch_sub(m)==m&&!stop)finish(w);
                    return true;
                };
                #pragma omp parallel
                {
                    for(unsigned k;!stop&&(k=taken++)<piece.size();){
                        auto& w=piece[k];if(!share::rect(errand[k],w.r)||called()){++begun;continue;}
                        w.glow.reset(w.r.x,w.r.y,w.r.w,w.r.h);
                        w.code=errand[k];w.wide=w.r.w/32;w.height=(shortList||(w.r.w==32&&w.r.h==8&&
                    k+unsigned(omp_get_num_threads())>piece.size()))?2:8;w.all=w.wide*((w.r.h+w.height-1)/w.height);w.left=w.all;w.data.assign(16+3*size_t(w.r.w)*w.r.h,0);w.open.store(true,std::memory_order_release);++begun;
                        while(step(w));
                    }
                    // Nothing left to begin: help where the most time is still to come.
                    ++idle;
                    while(!stop){
                        const bool all=begun.load()==piece.size();Shared* best=nullptr;double most=0;
                        for(auto& w:piece)if(w.open.load(std::memory_order_acquire)){const unsigned n=w.next.load();if(n>=w.all)continue;const unsigned drawn=w.all-w.left.load();const double c=double(w.all-n)*(drawn?double(w.took.load())/drawn:1e6);if(c>most){most=c;best=&w;}}
                        if(!best){if(all)break;std::this_thread::yield();continue;}
                        step(*best);
                    }
                }
                if(!ready.empty()&&SSL_write(s,ready.data(),int(ready.size()))!=int(ready.size()))return;
                sent=done;
            }else if(shareable){
                std::atomic<bool> stop{false};std::mutex line;std::atomic<uint32_t> longest{0};
                // Work of its own comes first: looked for before every eight rows, not only after a whole rectangle (which can take a second of thread time).
                const auto called=[&]{pollfd p{SSL_get_fd(s),POLLIN,0};if(::poll(&p,1,0)>0)stop=true;return stop.load(std::memory_order_relaxed);};
                const uint32_t ready=us(start);if(SSL_pending(s))stop=true;
                // PERI_SHARE_TEAM=1: all threads draw a piece together, eight rows each, in the order of the list. The dearest piece is no longer one thread's work; the bytes sent are the same.
                if(share::team()){
                    struct Joint {glow_packet::Grid glow;std::vector<uint8_t> data;std::atomic<unsigned> left{0};std::atomic<uint32_t> took{0};};
                    std::vector<Joint> joint(errand.size());std::vector<std::pair<unsigned,unsigned>> spans;
                    for(unsigned k=0;k<errand.size();++k)if(errand[k]<plan.size()){
                        const unsigned rows=rowsOf(plan[errand[k]]);joint[k].left=(rows+7)/8;joint[k].data.assign(16+sizeOf(plan[errand[k]]),0);
                        const auto& a=plan[errand[k]];joint[k].glow.reset(a.x0,tiles[0].y+unsigned(a.second),a.x1-a.x0,rows);
                        for(unsigned r=0;r<rows;r+=8)spans.push_back({k,r});}
                    #pragma omp parallel for schedule(dynamic,1)
                    for(int n=0;n<int(spans.size());++n){
                        if(called())continue;
                        const auto [k,r]=spans[n];auto& b=joint[k];const auto& a=plan[errand[k]];const auto& t=tiles[0];const auto from=Clock::now();
                        const unsigned wide=a.x1-a.x0,rows=rowsOf(a),y=t.y+unsigned(a.second);
                        peri::colonies::workerFrame=projections[t.view];peri::geo::gardenPieces={};peri::geo::gardenBand={int(t.y),int(t.y+t.h),int(left[0]),int(left[0]+width[0])};
                        {glow_packet::Scope bindLight(b.glow);
                         renderStrided(views[t.view],a.x0,a.x1,y+r,y+min(rows,r+8),b.data.data()+16+3*size_t(r)*wide,wide);}
                        peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
                        const uint32_t took=us(from);b.took+=took;for(uint32_t old=longest;old<took&&!longest.compare_exchange_weak(old,took););
                        if(b.left.fetch_sub(1)!=1)continue;
                        const uint32_t head[]={uint32_t(b.data.size()),q.id,share::part|errand[k],b.took.load()};memcpy(b.data.data(),head,16);
                        glow_packet::suffix(b.data,b.glow);b.glow={};
                        std::lock_guard l(line);
                        if(stop.load())continue;
                        if(SSL_write(s,b.data.data(),int(b.data.size()))!=int(b.data.size())){stop=true;continue;}
                        ++sent;
                        pollfd p{SSL_get_fd(s),POLLIN,0};if(SSL_pending(s)||::poll(&p,1,0)>0)stop=true;
                    }
                }else
                #pragma omp parallel for schedule(dynamic,1)
                for(int k=0;k<int(errand.size());++k){
                    const unsigned j=errand[k];
                    if(j>=plan.size()||called())continue;
                    const auto before=Clock::now();
                    const auto& a=plan[j];const auto& t=tiles[0];const auto& c=views[t.view];
                    const unsigned wide=a.x1-a.x0,rows=rowsOf(a),y=t.y+unsigned(a.second);
                    std::vector<uint8_t> data(16+sizeOf(a),0);
                    glow_packet::Grid light(a.x0,y,wide,rows);
                    {glow_packet::Scope bindLight(light);peri::colonies::workerFrame=projections[t.view];
                     peri::geo::gardenPieces={};peri::geo::gardenBand={int(t.y),int(t.y+t.h),int(left[0]),int(left[0]+width[0])};
                     for(unsigned r=0;r<rows&&(!r||!called());r+=8){
                         const auto from=Clock::now();renderStrided(c,a.x0,a.x1,y+r,y+min(rows,r+8),data.data()+16+3*size_t(r)*wide,wide);
                         const uint32_t took=us(from);for(uint32_t old=longest;old<took&&!longest.compare_exchange_weak(old,took););}
                     peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};}
                    if(stop)continue;                                      // not finished: the gateway gives it back to the owner
                    const uint32_t head[]={uint32_t(data.size()),q.id,share::part|j,us(before)};memcpy(data.data(),head,16);
                    glow_packet::suffix(data,light);
                    std::lock_guard l(line);
                    if(SSL_write(s,data.data(),int(data.size()))!=int(data.size())){stop=true;continue;}
                    ++sent;
                    // Work of its own is waiting: finish nothing more for others.
                    pollfd p{SSL_get_fd(s),POLLIN,0};if(SSL_pending(s)||::poll(&p,1,0)>0)stop=true;
                }
                static const bool note=std::getenv("PERI_SHARE_TELL")!=nullptr;
                if(note)fprintf(stderr,"AID %u of %u sent, ready after %u us, longest eight rows %u us, over after %u us%s\n",sent,unsigned(errand.size()),ready,longest.load(),us(start),stop?", called away":"");
            }
            uint32_t reply[]={uint32_t(16+sizeof(Report)),q.id,1,us(start)};Report r{};r.render=sent;
            if(SSL_write(s,reply,16)!=16||SSL_write(s,&r,sizeof r)!=int(sizeof r))return;
            continue;
        }
        // What the gateway assigned for this order, and the end of its foreign units, in the words of a helper that is through.
        const auto through=[&](unsigned sent){
            std::vector<uint8_t> m(16+sizeof(Report));const uint32_t head[]={uint32_t(m.size()),task.batch,1,us(start)};Report r{};r.render=sent;
            memcpy(m.data(),head,16);memcpy(m.data()+16,&r,sizeof r);return m;
        };
        const bool abroad=given&&(share::race()||!task.units.empty())&&shareable&&plan.size()>=8&&!openFailed.load(std::memory_order_relaxed);
        // cannot be done here: say so at once. ~0 = the assignment was refused (it does not cover the strip exactly once), said even without foreign units if they have a batch number; 0 = accepted, but nothing for others
        const bool refused=asked&&chart.at.empty();
        if((refused&&task.batch)||(asked&&!task.units.empty()&&!abroad)){const auto m=through(refused?~0u:0u);if(SSL_write(s,m.data(),int(m.size()))!=int(m.size()))return;}
        if(shareable&&plan.size()>=8){
            // Draw in the machine's own order from the front; the board counts by place, so translate.
            std::vector<unsigned> turn(plan.size());                       // k-th in the board = plan index
            {unsigned k=0;for(const auto& a:jobs)if(a.second>=0){
                const auto it=std::lower_bound(plan.begin(),plan.end(),a,[](auto& x,auto& y){return x.second!=y.second?x.second<y.second:x.x0<y.x0;});
                turn[k++]=unsigned(it-plan.begin());}}
            std::vector<uint32_t> bytes;for(const auto& a:plan)bytes.push_back(sizeOf(a));
            if(given){halves.resize(plan.size());for(size_t j=0;j<plan.size();++j){const auto& a=plan[j];auto& b=halves[j];b.x=a.x0-left[0];b.y=unsigned(a.second);b.w=a.x1-a.x0;b.h=rowsOf(a);}}
            std::atomic<uint32_t> landed{0},coded{0};static thread_local bool outsideReader=false;outsideReader=false;      // times of this strip for the gateway, us after the order
            const auto land=[&](unsigned j,const uint8_t* data,bool half){
                if(outsideReader)landed=us(start);
                if(const auto* src=glow_packet::incoming;src&&!src->empty()){
                    // Coded pieces are aligned and indivisible. A row task
                    // may cover only part of its first or last camera cell.
                    if(given)stripGlow[0][0].put(*src);
                    else stripGlow[0][0].add(*src);
                }
                const auto& a=plan[j];const unsigned wide=a.x1-a.x0,rows=rowsOf(a),stride=width[0],x=a.x0-left[0];
                if(half){halves[j].data.assign(data,data+size_t(wide)*rows*3/2);publish(0,a);return;}
                for(unsigned r=0;r<rows;++r)memcpy(out[0].rgb.data()+3*((size_t(a.second)+r)*stride+x),data+3*size_t(r)*wide,3*wide);
                publish(0,a);
            };
            // A rectangle of this strip that others need too stands among the foreign units as well: drawn once, for both.
            if(abroad){
                std::vector<uint8_t> both(plan.size(),0);for(const auto u:task.units)if(const auto it=chart.at.find(u);it!=chart.at.end())both[it->second.j]=1;
                task.own.erase(std::remove_if(task.own.begin(),task.own.end(),[&](uint32_t j){return both[j]!=0;}),task.own.end());
            }
            if(given){
                const auto& t=tiles[0];
                for(const auto j:task.own){const auto& p=plan[j];const int y=int(t.y)+int(p.second);tight.include({int(p.x0),int(p.x1),y,y+int(rowsOf(p))});shown->push_back({y,y+int(rowsOf(p)),int(p.x0),int(p.x1)});}
                if(abroad)for(const auto code:task.units){share::Rect r;if(share::rect(code,r)){tight.include({int(r.x),int(r.x+r.w),int(r.y),int(r.y+r.h)});shown->push_back({int(r.y),int(r.y+r.h),int(r.x),int(r.x+r.w)});}}
                if(tight.valid())tight=common(views[t.view],tight);
                framed=true;
            }
            const bool remembers=cut::enabled()&&given&&contexts[0]&&!(options[0].reset&2u);
            letGo=0;uint32_t before=0;
            if(remembers){
                auto& past=contexts[0]->past;past.keep(contexts[0]->image(),cut::View::of(views[tiles[0].view]),left[0],tiles[0].y,width[0],tiles[0].h);before=past.id;
                kept.resize(plan.size());for(size_t j=0;j<plan.size();++j){const auto& a=plan[j];kept[j]={a.x0-left[0],unsigned(a.second),a.x1-a.x0,rowsOf(a),{}};}
                showOld=[&](unsigned j){publish(0,plan[j]);};
            }
            // For the next picture, once this strip is encoded.
            const auto remember=[&]{
                if(!remembers)return;auto& past=contexts[0]->past;{std::lock_guard l(past.gate);past.id=before;}
                const auto cost=share::board.times();std::vector<std::array<unsigned,4>> old;for(size_t j=0;j<kept.size();++j)if(cost[j]==share::stale)old.push_back({kept[j].x,kept[j].y,kept[j].w,kept[j].h});
                past.done(q.id,contexts[0]->image(),old);
            };
            // A remote assignment can be late even when both sets of local jobs
            // have finished. At Glacia's orbital horizon allow idle owner threads
            // to render the missing current-camera pixels on the side. The original
            // assignment deadline still applies to every outgoing helper job.
            const auto& watch=views[tiles[0].view];
            const unsigned helperPatience=task.patience;
            const bool recover=given&&!task.away.empty()&&helperPatience>24&&
                watch.nearBody==4&&watch.tanHalf>.53f&&watch.tanHalf<.57f&&[&]{
                    const auto* v=watch.nearEye;
                    const double d=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
                    return d>11.105*11.105&&d<=11.182*11.182;
                }();
            if(recover)task.patience=24;
            glowTicket=q.id;glowPlan.clear();
            if(!given)for(const auto& a:plan)glowPlan.push_back({a.x0,tiles[0].y+unsigned(a.second),a.x1-a.x0,rowsOf(a)});
            share::board.begin(q.id,bytes,turn,land,given?&task:nullptr);
            task.patience=helperPatience;
            // Foreign units (abroad): the reader is the only one that touches the connection while the piece is drawn, so everything that leaves goes through its mailbox.
            // The strip is encoded by whoever completes it, while the other threads still draw for others.
            std::mutex post;std::vector<std::vector<uint8_t>> mail;std::atomic<bool> opened{false},sealed{false};std::atomic<unsigned> ownTaken{0},unitTaken{0},unitSent{0};
            // While the piece is drawn, one thread reads this connection: wishes and finished rectangles. It stops at the first other message.
            int wake[2]={-1,-1};std::atomic<bool> lost{::pipe2(wake,O_CLOEXEC)!=0};
            const auto send=[&](std::vector<uint8_t> m){{std::lock_guard l(post);mail.push_back(std::move(m));}if(::write(wake[1],"m",1)!=1)lost=true;};
            const auto flush=[&]{
                std::vector<std::vector<uint8_t>> now;{std::lock_guard l(post);now.swap(mail);}
                bool strip=false;std::vector<uint8_t> all;
                for(const auto& m:now){uint32_t w[3]{};if(m.size()>=16)memcpy(w,m.data(),12);strip|=w[1]==q.id&&w[2]==(policy==5?0x80000000u:1u);all.insert(all.end(),m.begin(),m.end());}
                const bool sent=all.empty()||SSL_write(s,all.data(),int(all.size()))==int(all.size());
                if(strip)stripWay=std::max(1u,us(start)-coded);
                return sent;
            };
            const auto clockList=[&]{
                const auto cost=share::board.times();std::vector<uint32_t> list={uint32_t(16+12*(plan.size()+3)),q.id,share::part|share::clock,us(start)};
                for(size_t j=0;j<plan.size();++j){const auto& a=plan[j];list.push_back(a.x0|(tiles[0].y+unsigned(a.second))<<16);list.push_back((a.x1-a.x0)|rowsOf(a)<<16);list.push_back(cost[j]);}
                // Three entries without cost and area: when the last piece was here, the strip before, this machine's clock at the order, and what the kernel knows of the way.
                tcp_info way{};socklen_t size=sizeof way;if(getsockopt(measureFd,IPPROTO_TCP,TCP_INFO,&way,&size))way={};
                const auto begunAt=uint32_t(chrono::duration_cast<chrono::microseconds>(start.time_since_epoch()).count());
                for(const uint32_t v:{landed.load(),stripWay.load(),0u,begunAt,uint32_t(way.tcpi_rtt),0u,uint32_t(way.tcpi_total_retrans),0xffffffffu,0u})list.push_back(v);
                return list;
            };
            static const bool tell=std::getenv("PERI_SHARE_TELL")!=nullptr;
            const auto report=[&]{
                if(tell)fprintf(stderr,"SHARE %u %u tasks, %u helped, %u redrawn, %u late, %u saved, %u us\n",q.id,unsigned(plan.size()),share::board.tally.helped,share::board.tally.redrawn,share::board.tally.late,share::board.tally.saved,us(start));
            };
            const auto packet=[&]{
                const auto& b=out[0];const uint32_t size=uint32_t(16+sizeof(Report)+b.jpg.size()+trailer);
                wire.resize(size);if(stamped)stamp();
                uint32_t head[]={size,q.id,policy==5?0x80000000u:1u,us(start)};coded=head[3];
                memcpy(wire.data(),head,16);memcpy(wire.data()+16,&b.stat,sizeof(Report));
                if(!b.jpg.empty())memcpy(wire.data()+16+sizeof(Report),b.jpg.data(),b.jpg.size());
            };
            const auto seal=[&]{
                cutOwn();
                if(!abroad||!opened||!share::board.whole()||sealed.exchange(true))return;
                if(openFailed.load(std::memory_order_relaxed)){lost=true;return;}
                if(share::tiles()&&reply::rows(s)){const auto l=clockList();const auto* p=reinterpret_cast<const uint8_t*>(l.data());send({p,p+4*l.size()});}
                report();encode(0);out[0].remaining=0;packet();send(wire);remember();
            };
            InlineHelp helpOrder{abroad&&!task.units.empty()?task.batch:0u};
            std::thread reader([&]{
                outsideReader=true;
                while(!lost){
                    if(abroad&&!flush()){lost=true;break;}
                    if((abroad&&holding)||!SSL_pending(s)){
                        pollfd p[2]={{abroad&&holding?-1:SSL_get_fd(s),POLLIN,0},{wake[0],POLLIN,0}};
                        if(::poll(p,2,-1)<0){if(errno==EINTR)continue;lost=true;break;}
                        if(p[1].revents){
                            if(!abroad)break;
                            char b[64];const auto n=::read(wake[0],b,sizeof b);
                            if(n>0&&std::memchr(b,'x',size_t(n))){if(!flush())lost=true;break;}
                            continue;
                        }
                    }
                    // The first byte alone, without the library's own retry: a pure connection record must send us back to poll, not block the finished piece.
                    Cmd m;SSL_clear_mode(s,SSL_MODE_AUTO_RETRY);const int first=SSL_read(s,&m,1);const int why=first>0?0:SSL_get_error(s,first);SSL_set_mode(s,SSL_MODE_AUTO_RETRY);
                    if(why==SSL_ERROR_WANT_READ)continue;
                    if(first!=1||!receive(s,reinterpret_cast<uint8_t*>(&m)+1,sizeof m-1)){lost=true;break;}
                    if(m.magic!=magic||m.cams||m.quality!=share::word){held=m;holding=true;share::board.hurry();if(abroad)continue;break;}
                    if(!shareMessage(m,sealed.load()?&helpOrder:nullptr)){lost=true;break;}
                    if(abroad)seal();
                }
            });
            struct Joint {std::atomic<unsigned> left{0};std::atomic<uint32_t> took{0};};
            std::vector<Joint> joint(share::team()?plan.size():0);std::vector<std::pair<unsigned,unsigned>> begun;std::mutex table;   // begun: {piece, its next row}
            // Offer three more rows of work, not three more wire results.
            // One allocation, light collector, commit and timing sample per cell.
            struct OwnerRows {
                glow_packet::Grid glow;
                std::vector<uint8_t> rgb;
                std::atomic<unsigned> left{4},took{0};
                bool race=false;
            };
            struct Band {unsigned index,y;bool foreign;};
            std::vector<OwnerRows> cells(plan.size());
            std::deque<Band> bands;
            std::mutex bandGate;
            std::atomic<bool> moreBands{false};
            std::atomic<unsigned> publishedUnits{0};
            const auto offerBands=[&](unsigned k,bool foreign){
                bool wake=false;
                {
                    std::lock_guard l(bandGate);
                    wake=bands.empty();
                    for(unsigned y=2;y<8;y+=2)bands.push_back({k,y,foreign});
                    moreBands.store(true,std::memory_order_release);
                }
                if(wake)share::board.offerRows();
            };
            const auto takeBand=[&](Band& job){
                if(!moreBands.load(std::memory_order_acquire))return false;
                std::lock_guard l(bandGate);
                if(bands.empty())return false;
                job=bands.front();
                bands.pop_front();
                if(bands.empty())moreBands.store(false,std::memory_order_release);
                return true;
            };
            const auto drawBand=[&](unsigned j,unsigned y){
                auto& b=cells[j];
                if(b.race&&!share::board.still(j))return;
                const auto t=Clock::now();
                const auto& a=plan[j];const auto& tile=tiles[0];
                const unsigned stride=width[0],dy=unsigned(a.second)+y;
                auto* dst=b.race?b.rgb.data()+3*y*32:
                    out[0].rgb.data()+3*(size_t(dy)*stride+a.x0-left[0]);
                frameAt(tile.view,{int(a.x0),int(a.x1),int(tile.y+dy),int(tile.y+dy+2)},{int(tile.y),int(tile.y+tile.h),int(left[0]),int(left[0]+stride)});
                {
                    glow_packet::Scope light(b.race?&b.glow:(collectGlow?&stripGlow[0][0]:nullptr));
                    renderStrided(views[tile.view],a.x0,a.x1,tile.y+dy,tile.y+dy+2,dst,b.race?32:stride);
                }
                peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
                b.took.fetch_add(us(t),std::memory_order_relaxed);
                if(b.left.fetch_sub(1,std::memory_order_acq_rel)!=1)return;
                const auto elapsed=b.took.load(std::memory_order_relaxed);
                if(b.race){
                    glow_packet::Landing winner(b.glow);
                    if(share::board.settle(j,b.rgb.data(),elapsed)){
                        demand.record(a,elapsed);
                        __atomic_fetch_add(&out[0].stat.render,elapsed,__ATOMIC_RELAXED);
                    }
                }else{
                    publish(0,a);
                    demand.record(a,elapsed);
                    __atomic_fetch_add(&out[0].stat.render,elapsed,__ATOMIC_RELAXED);
                    share::board.drawn(j,elapsed);
                }
                seal();
            };
            // Preserve a whole-cell render while the queue can still
            // occupy this team. When short, expose the remaining rows.
            const size_t totalJobs=given?task.own.size()+task.units.size():plan.size();
            std::atomic<unsigned> claimed{0};
            const auto tail=[&](){
                const size_t i=claimed.fetch_add(1,std::memory_order_relaxed);
                return i+unsigned(omp_get_num_threads())>totalJobs;
            };
            struct RowOffer {
                bool split=false;
                share::Rect r;
                std::vector<uint8_t> data;
                glow_packet::Grid glow;
                std::atomic<unsigned> next{0},left{0};
                std::atomic<uint32_t> took{0};
            };
            std::vector<RowOffer> offers(abroad?task.units.size():0);
            #pragma omp parallel
            {
                #pragma omp single nowait
                {for(const auto& a:jobs)if(a.second<0)dispatch(a);
                 opened=true;seal();}
                bool again=false;std::vector<uint8_t> side;
                const auto produce=[&](unsigned k,unsigned y){
                    auto& b=offers[k];
                    const auto shared=chart.at.find(task.units[k]);
                    const auto had=[&]{return (helpOrder.stopped.load())||(share::race()&&shared!=chart.at.end()&&share::board.delivered(shared->second.j));};
                    if(!y){
                        if(!share::rect(task.units[k],b.r)||us(start)>=task.patience*1000u||had()){++publishedUnits;return;}
                        b.data.assign(16+3*size_t(b.r.w)*b.r.h,0);
                        b.glow.reset(b.r.x,b.r.y,b.r.w,b.r.h);
                        b.split=tail()&&b.r.w==32&&b.r.h==8;
                        b.left.store(b.split?4u:(b.r.h+7)/8,std::memory_order_relaxed);
                        // Row zero belongs to the starter. Publish the immutable
                        // geometry and the allocation before offering row eight.
                        if(b.split)offerBands(k,true);
                        else if(b.r.h>8)b.next.store(8,std::memory_order_release);
                        ++publishedUnits;
                    }
                    const auto r=b.r;
                    do{
                        if(y&&had())return;
                        const auto before=Clock::now();
                        const share::Rect row{r.x,r.y+y,r.w,b.split?2u:min(8u,r.h-y)};
                        {glow_packet::Scope bindLight(b.glow);paint(row,b.data.data()+16+3*size_t(y)*r.w,had);}
                        b.took.fetch_add(us(before),std::memory_order_relaxed);
                        // Only the last writer sees and sends the complete RGB.
                        // A cancelled row never decrements left, so partial
                        // results cannot escape. Storage lives to the barrier.
                        if(b.left.fetch_sub(1,std::memory_order_acq_rel)==1){
                            if(had())return;
                            auto data=std::move(b.data);
                            const uint32_t head[]={uint32_t(data.size()),task.batch,share::part|task.units[k],b.took.load(std::memory_order_relaxed)};
                            memcpy(data.data(),head,16);
                            if(shared!=chart.at.end()){
                                glow_packet::Landing winner(b.glow);
                                const auto cut=trim(shared->second,data.data()+16);
                                share::board.land(q.id,shared->second.j,cut.data(),uint32_t(cut.size()));
                            }
                            slim(data,r);
                            glow_packet::suffix(data,b.glow);b.glow={};
                            send(std::move(data));++unitSent;seal();
                            return;
                        }
                        if(b.split)return;
                        y=b.next.fetch_add(8,std::memory_order_relaxed);
                    }while(y<r.h);
                };
                const auto unit=[&]{
                    if(helpOrder.stopped.load())unitTaken=unsigned(task.units.size());
                    const unsigned k=unitTaken++;if(k>=task.units.size()){unitTaken=unsigned(task.units.size());return;}
                    produce(k,0);
                };
                const auto nextOwner=[&](bool* beside,bool first){
                    for(;;){
                        auto j=share::board.next(beside,false,first);
                        if(j<share::board.later)return j;
                        // Oldest unfinished subrows come first when the board is empty.
                        Band job{};
                        if(takeBand(job)){
                            if(job.foreign)produce(job.index,job.y);
                            else drawBand(job.index,job.y);
                            continue;
                        }
                        bool worked=false;
                        for(unsigned k=0;k<offers.size();++k){
                            auto& b=offers[k];
                            const unsigned n=b.next.load(std::memory_order_acquire);
                            if(!n||n>=b.r.h)continue;
                            const unsigned y=b.next.fetch_add(8,std::memory_order_relaxed);
                            if(y>=b.r.h)continue;
                            produce(k,y);worked=true;break;
                        }
                        if(worked)continue;
                        // A strip can finish before the starter has published its
                        // last foreign job. Do not lose the entire idle team there.
                        if(abroad&&!lost&&!(helpOrder.stopped.load())&&
                           publishedUnits.load(std::memory_order_acquire)<offers.size()){
                            if(unitTaken<offers.size())unit();
                            else std::this_thread::yield();
                            continue;
                        }
                        if(j==share::none){
                            if(moreBands.load(std::memory_order_acquire))continue;
                            return j;
                        }
                        j=share::board.next(beside,true,first,&moreBands);
                        if(j!=share::board.later)return j;
                    }
                };
                const auto pick=[&](unsigned& r)->unsigned{                // rows of a piece somebody has begun come before a new piece
                    // Both lists come dearest first: they are used up in step, so that no dear piece starts at the end, whoever waits for it.
                    if(abroad)while(unitTaken<task.units.size()&&!lost){
                        const uint64_t mine=std::max<uint64_t>(1,task.own.size()),taken=ownTaken+share::board.outside;
                        if(uint64_t(unitTaken)*mine<taken*task.units.size()||taken>=task.own.size()){
                            const bool due=taken>=task.own.size();
                            if(due&&!recover&&joint.empty()){const unsigned j=share::board.next(share::first()?&again:nullptr,false,true);if(j<share::board.later)return j;}
                            unit();continue;
                        }
                        break;
                    }
                    if(abroad)++ownTaken;
                    // Only at this point have all foreign jobs been claimed. Keep
                    // the original policy for local jobs. A recovered job must
                    // remain landable until the first complete result wins.
                    const bool first=share::first();
                    auto* beside=(first||recover)?&again:nullptr;
                    if(joint.empty())return nextOwner(beside,first);
                    again=false;
                    {std::lock_guard l(table);if(!begun.empty()){auto& b=begun.front();const unsigned j=b.first;r=b.second;b.second+=8;if(b.second>=rowsOf(plan[j]))begun.erase(begun.begin());return j;}}
                    const unsigned j=nextOwner(beside,false);r=0;
                    if(j!=share::none&&!again){joint[j].left=(rowsOf(plan[j])+7)/8;joint[j].took=0;if(rowsOf(plan[j])>8){std::lock_guard l(table);begun.push_back({j,8});}}
                    return j;
                };
                unsigned from=0;
                for(unsigned j;(j=pick(from))!=share::none;){
                    const auto t=Clock::now();
                    if(!again&&!joint.empty()){
                        const auto& a=plan[j];const auto& q0=tiles[0];const unsigned stride=width[0],dy=unsigned(a.second)+from;
                        frameAt(q0.view,{int(a.x0),int(a.x1),int(q0.y+dy),int(q0.y+dy+min(rowsOf(a)-from,8u))},{int(q0.y),int(q0.y+q0.h),int(left[0]),int(left[0]+stride)});
                        {glow_packet::Scope bindLight(stripGlow[0][0]);
                         renderStrided(views[q0.view],a.x0,a.x1,q0.y+dy,q0.y+dy+min(rowsOf(a)-from,8u),out[0].rgb.data()+3*(size_t(dy)*stride+a.x0-left[0]),stride);}
                        peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
                        joint[j].took+=us(t);if(joint[j].left.fetch_sub(1)!=1)continue;
                        const auto took=joint[j].took.load();publish(0,a);
                        demand.record(a,took);__atomic_fetch_add(&out[0].stat.render,took,__ATOMIC_RELAXED);share::board.drawn(j,took);seal();continue;
                    }
                    if((tail()||again)&&plan[j].x1-plan[j].x0==32&&rowsOf(plan[j])==8){
                        auto& b=cells[j];b.race=again;
                        if(again){
                            b.rgb.resize(32*8*3);
                            b.glow.reset(plan[j].x0,tiles[0].y+unsigned(plan[j].second),32,8);
                        }
                        offerBands(j,false);
                        drawBand(j,0);
                        continue;
                    }
                    if(!again){dispatch(plan[j]);share::board.drawn(j,us(t));seal();continue;}
                    // Its helper may still deliver: draw on the side exactly as a helper does, and stop as soon as the rectangle has landed.
                    const auto& a=plan[j];const auto& q0=tiles[0];const unsigned wide=a.x1-a.x0,rows=rowsOf(a),y=q0.y+unsigned(a.second);
                    side.assign(sizeOf(a),0);
                    glow_packet::Grid retry(a.x0,y,wide,rows);
                    frameAt(q0.view,{int(a.x0),int(a.x1),int(y),int(y+rows)},{int(q0.y),int(q0.y+q0.h),int(left[0]),int(left[0]+width[0])});
                    bool whole=true;
                    {glow_packet::Scope bindLight(retry);
                     for(unsigned r=0;r<rows&&(whole=share::board.still(j));r+=8)renderStrided(views[q0.view],a.x0,a.x1,y+r,y+min(rows,r+8),side.data()+3*size_t(r)*wide,wide);}
                    peri::geo::gardenPieces={};peri::geo::gardenBand={};peri::colonies::workerFrame={};
                    if(whole){glow_packet::Landing winner(retry);const auto took=us(t);demand.record(a,took);if(share::board.settle(j,side.data(),took))__atomic_fetch_add(&out[0].stat.render,took,__ATOMIC_RELAXED);seal();}
                }
                seal();
            }
            if(abroad&&!task.units.empty())send(through(unitSent));
            if(wake[1]>=0&&::write(wake[1],"x",1)!=1)lost=true;
            reader.join();for(int f:wake)if(f>=0)::close(f);
            share::board.end();
            if(lost)return;
            if(abroad){if(!sealed)return;continue;}
            // For the live picture of the load: where each rectangle lies and what it cost. Leaves while the piece is being encoded.
            if(share::tiles()&&reply::rows(s)){
                const auto list=clockList();
                if(SSL_write(s,list.data(),int(4*list.size()))!=int(4*list.size()))return;
            }
            report();
            if(openFailed.load(std::memory_order_relaxed))return;
            encode(0);out[0].remaining=0;
            if(policy==5){
                if(remotePort)route.emit(0,out[0],us(start));
                packet();
                if(SSL_write(s,wire.data(),int(wire.size()))!=int(wire.size()))return;
                stripWay=std::max(1u,us(start)-coded);
                remember();continue;
            }
        }else
#endif
        if(policy==5 && direct && q.quality==103){
            // Race different cameras in one OpenMP region. When the last
            // producer for a cut reaches x264 it may immediately emit its
            // Annex B packet. Only the writer touches SSL or the wire buffer.
            // Subsequent renders run concurrently with the earlier encode.
            bool failed=false;
            #pragma omp parallel for schedule(dynamic,1)
            for(int j=0;j<int(jobs.size());++j){
                const auto& task=jobs[j];
                const int i=task.first;
                dispatch(task);
                if(__atomic_sub_fetch(&out[i].remaining,1,__ATOMIC_ACQ_REL)!=0||openFailed.load(std::memory_order_relaxed))continue;
                encode(i);
                #pragma omp critical(early_reply)
                {
                    if(!failed){
                        if(remotePort)route.emit(i,out[i],us(start));
                        const auto& b=out[i];
                        uint32_t size=uint32_t(16+sizeof(Report)+b.jpg.size()+trailer);
                        wire.resize(size);
                        if(stamped)stamp();
                        uint32_t head[]={size,q.id,0x80000000u|uint32_t(i),us(start)};
                        memcpy(wire.data(),head,16);
                        memcpy(wire.data()+16,&b.stat,sizeof(Report));
                        if(!b.jpg.empty())memcpy(wire.data()+16+sizeof(Report),b.jpg.data(),b.jpg.size());
                        failed=SSL_write(s,wire.data(),int(size))!=int(size);
                    }
                }
            }
            if(failed||openFailed.load(std::memory_order_relaxed))return;
            continue;
        }else if(policy==1){
            // Tile fusion keeps all RGB work in one core's cache.
            #pragma omp parallel for schedule(dynamic,1)
            for(int i=0;i<int(q.tiles);i++){
                draw(i,0,tiles[i].h);
                encode(i);
            }
        }else if(policy==2||policy==3){
            // The final producer for each strip can encode immediately.
            // Acquire/release publishes every disjoint RGB span to that thread.
            #pragma omp parallel for schedule(dynamic,1)
            for(int j=0;j<int(jobs.size());++j){
                const auto& task=jobs[policy==2?j:jobs.size()-1-j];
                const int i=task.first;
                dispatch(task);
                if(__atomic_sub_fetch(&out[i].remaining,1,__ATOMIC_ACQ_REL)==0&&!openFailed.load(std::memory_order_relaxed))encode(i);
            }
        }else{
            #pragma omp parallel
            {
                if(policy==4){
                    #pragma omp for schedule(static,1)
                    for(int j=0;j<int(jobs.size());++j)draw(jobs[j].first,jobs[j].second,q.grain);
                }else{
                    #pragma omp for schedule(dynamic,1)
                    for(int j=0;j<int(jobs.size());++j)draw(jobs[j].first,jobs[j].second,q.grain);
                }
                #pragma omp for schedule(dynamic,1)
                for(int i=0;i<int(q.tiles);i++)encode(i);
            }
        }
        if(openFailed.load(std::memory_order_relaxed))return;
        if(remotePort)for(unsigned i=0;i<q.tiles;++i)route.emit(i,out[i],us(start));
#ifdef PERI_NATIVE
        if(rawRegion){
            // A packed part is always shorter. Move subsequent raw spans
            // forward only after all parallel row producers have finished.
            size_t dest=16+sizeof(Report)*q.tiles;
            for(unsigned i=0;i<q.tiles;++i){
                const auto& b=out[i];
                if(b.stat.encode&packed420::flag)std::memcpy(wire.data()+dest,b.jpg.data(),b.stat.bytes);
                else if(dest!=plane[i])std::memmove(wire.data()+dest,wire.data()+plane[i],b.stat.bytes);
                dest+=b.stat.bytes;
            }
            wire.resize(dest+trailer);
        }
#endif
        if(!rawRegion){
            size_t size=16+sizeof(Report)*q.tiles+trailer;
            for(auto& b:out)size+=b.jpg.size();
            wire.resize(size);
        }
        const size_t size=wire.size();
        if(stamped)stamp();
        uint32_t header[]={uint32_t(size),q.id,q.tiles,us(start)};
        memcpy(wire.data(),header,16);
        auto p=wire.data()+16;
        for(auto& b:out){memcpy(p,&b.stat,sizeof(Report));p+=sizeof(Report);}
        if(!rawRegion)for(auto& b:out)if(!b.jpg.empty()){memcpy(p,b.jpg.data(),b.jpg.size());p+=b.jpg.size();}
        if(SSL_write(s,wire.data(),int(size))!=int(size))return;
        if(mode){
            if(!companion){
                try{companion=std::make_unique<reply::Lane>(context,remote,SSL_get_fd(s));}
                catch(...){continue;}
            }
            companion->submit(mode,q.id,wire.data(),unsigned(size));
        }
    }
}
int surveyHarbor();

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
extern "C" bool peri_civ_prepare();
extern "C" void peri_civ_shutdown();
extern "C" const char* peri_civ_report();
static bool preparePlaces(){
    const char* enabled="1";
    if(!enabled || !std::strcmp(enabled,"0"))return true;
    const char* where=std::getenv("PERI_CIV_PLACES");
    if(std::strcmp(enabled,"1")||!where||!*where){
        std::fputs("PERI_CIV requires a sealed places index\n",stderr);
        return false;
    }
    const bool ready=peri_civ_prepare();
    const char* report=peri_civ_report();
    if(!ready||!report||!*report||std::strstr(report,"FAILED")){
        std::fprintf(stderr,"PERI_CIV refused startup\n%s",report?report:"");
        return false;
    }
    // The light-only loader can return true even if lightSize failed.
    // Bind the readiness report to the signed index. A repeated name in
    // both inputs is still an error, even when the two counts match.
    std::vector<std::string> lights;
    std::ifstream index(where);
    if(!index){
        std::fputs("PERI_CIV cannot check distant light index\n",stderr);
        return false;
    }
    for(std::string row;std::getline(index,row);){
        if(row.find('\0')!=std::string::npos){
            std::fputs("PERI_CIV invalid places index\n",stderr);
            return false;
        }
        std::istringstream fields(row);
        std::string kind,name,file,body,more;
        if(!(fields>>kind)||kind.compare(0,5,"light")!=0)continue;
        if(kind!="light"||!(fields>>name>>file>>body)||(fields>>more)||
           body.size()!=1||body[0]<'0'||body[0]>'4'){
            std::fputs("PERI_CIV malformed distant light entry\n",stderr);
            return false;
        }
        const std::string readyLine=name+": light from afar ready";
        if(std::find(lights.begin(),lights.end(),readyLine)!=lights.end()){
            std::fputs("PERI_CIV duplicate distant light entry\n",stderr);
            return false;
        }
        lights.push_back(readyLine);
    }
    if(!index.eof()||index.bad()){
        std::fputs("PERI_CIV incomplete places index\n",stderr);
        return false;
    }
    static constexpr char suffix[]=": light from afar ready";
    std::vector<bool> seen(lights.size(),false);
    for(const char* line=report;*line;){
        const char* end=std::strchr(line,'\n');
        if(!end)end=line+std::strlen(line);
        const auto n=std::size_t(end-line);
        if(n>=sizeof(suffix)-1 && !std::memcmp(end-(sizeof(suffix)-1),suffix,sizeof(suffix)-1)){
            std::size_t at=lights.size();
            for(std::size_t k=0;k<lights.size();++k)
                if(n==lights[k].size() && !std::memcmp(line,lights[k].data(),n) && !seen[k]){at=k;break;}
            if(at==lights.size()){std::fputs("PERI_CIV ambiguous distant light report\n",stderr);return false;}
            seen[at]=true;
        }
        line=*end?end+1:end;
    }
    if(lights.empty() || std::count(seen.begin(),seen.end(),false) || std::strstr(report,": no light from afar")){
        std::fputs("PERI_CIV incomplete distant light report\n",stderr);return false;
    }
    for(const std::string& light:lights)std::fprintf(stderr,"PERI_CIV light %s\n",light.c_str());
    std::fputs("PERI_CIV all places ready before admission\n",stderr);
    return true;
}
#if __has_include("prime-list.hpp")
#include "prime-list.hpp"
// Exercise the actual city/room and lamp paths in this worker's address space.
#include "worker-landings-full.hpp"
// Report all failures, but do not enter the gateway on partial warm-up.
static bool primePlaces(){
    const auto start=Clock::now();
    unsigned views=0,failed=0;
    for(const auto& item:startup_views::pictures){
        const auto begin=Clock::now();
        const Camera& c=item.camera;
        bool ok=false;
        if(c.w==64&&c.h==36&&c.nearBody>=0&&c.nearBody<5){
            try{
                std::array<uint8_t,64*36*3> rgb{};
                render(c,0,c.h,rgb.data());
                ok=true;
            }catch(...){
                // Later entries may cover other places or a different clock.
            }
        }
        ++views;
        failed+=!ok;
        std::fprintf(stderr,"PERI_CIV prime id=%s body=%d status=%s ms=%.3f\n",
                     item.id,c.nearBody,ok?"ok":"failed",us(begin)*.001);
    }
    std::fprintf(stderr,"PERI_CIV prime complete views=%u failed=%u ms=%.3f\n",
                 views,failed,us(start)*.001);
    return views==58 && failed==0;
}
#else
#error "A release worker requires its pinned prime-list.hpp"
#endif
extern void renderPrime();
// PERI_PARKED_NODE=N: the worker whose own certificate says node-N shares its machine with the gateway, which never gives it a picture (parkFirst).
// It keeps its connection and every feed, but loads no places and draws no starting pictures, so that memory belongs to the gateway.
// The setting is the same on every machine; only the certificate decides. Unset: nothing changes.
static bool parkedNode(){
    const char* v=std::getenv("PERI_PARKED_NODE");
    if(!v||!*v||!std::strcmp(v,"0"))return false;
    std::FILE* f=std::fopen("keys/worker.crt","rb");
    if(!f)return false;
    X509* x=PEM_read_X509(f,nullptr,nullptr,nullptr);
    std::fclose(f);
    if(!x)return false;
    char cn[64]{};
    X509_NAME_get_text_by_NID(X509_get_subject_name(x),NID_commonName,cn,sizeof cn);
    X509_free(x);
    return std::string("node-")+v==cn;
}
int main(int argc,char** argv){
    if(argc==2&&std::strcmp(argv[1],"--harbor-survey")==0)return surveyHarbor();
    if(argc==2&&std::strcmp(argv[1],"--town-survey")==0)return surveyTowns();
    const bool prepare=argc==2&&std::strcmp(argv[1],"--prepare")==0;
    if(argc<3&&!prepare){cerr<<"worker HOST PORT [threads] or worker --prepare\n";return 2;}
    signal(SIGPIPE,SIG_IGN);
    int cores=clamp(argc>3?atoi(argv[3]):omp_get_num_procs(),1,64);
    omp_set_num_threads(cores);
    omp_set_dynamic(0);
    if(!prepare&&parkedNode())return 11;
    {
    // Load the worker's own immutable atlas once before serving a camera.
    // Parked processes never render and must keep their smaller memory budget.
    int fd=peri_live_sky();
    char atlasPath[64]{};
    if(fd>=0)std::snprintf(atlasPath,sizeof(atlasPath),"/proc/self/fd/%d",fd);
    size_t cells=0;
    const uint32_t* grid=peri_live_annual(&cells);
    const bool ready=peri_bind_assets_with_climate(grid,cells,fd>=0?atlasPath:nullptr)&&peri_warm_sky();
    if(fd>=0)::close(fd);
    if(!ready)return 1;
    // Stop speculative work before TLS, atexit and static teardown.
    struct ClosePreparation {
        bool active;
        ~ClosePreparation(){if(active)peri_civ_shutdown();}
    } closePreparation{prepare};
    if(!preparePlaces())return 9;
    Camera warm{8,8,0,.55f,{0,0,0},{0,0,1},{1,0,0},{0,1,0},0,{}};
    uint8_t sample[24];
    render(warm,0,1,sample);
    if(!primePlaces()||!primeLandings()){
        closePreparation.active=true;
        std::fputs("PERI_CIV refused startup: incomplete prime views\n",stderr);
        return 10;
    }
    if(prepare)return 0;
#ifdef PERI_CIVIC
    // Do immutable first-use work before advertising capacity.
    renderPrime();
    warmSettlements();
#endif
    }
#if defined(PERI_NATIVE) && defined(__linux__)
    worker_memory::prepare(cores);
#endif
    memory_keeper::begin();
    SSL_CTX *ctx=SSL_CTX_new(TLS_client_method());
    if(!ctx||!SSL_CTX_set_min_proto_version(ctx,TLS1_3_VERSION)||
       !SSL_CTX_load_verify_locations(ctx,"keys/ca.crt",nullptr)||
       !SSL_CTX_use_certificate_file(ctx,"keys/worker.crt",SSL_FILETYPE_PEM)||
       !SSL_CTX_use_PrivateKey_file(ctx,"keys/worker.key",SSL_FILETYPE_PEM)){
        ERR_print_errors_fp(stderr);return 1;
    }
    SSL_CTX_set_verify(ctx,SSL_VERIFY_PEER,nullptr);
    addrinfo hints{},*addrs;
    hints.ai_socktype=SOCK_STREAM;
    if(getaddrinfo(argv[1],argv[2],&hints,&addrs))return 1;
    for(;;){
        for(auto* a=addrs;a;a=a->ai_next){
            int fd=socket(a->ai_family,SOCK_STREAM,0);
            if(fd<0)continue;
            int one=1;
            setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));
            setsockopt(fd,SOL_SOCKET,SO_KEEPALIVE,&one,sizeof(one));
            timeval timeout{10,0};
            setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
            if(!connect(fd,a->ai_addr,a->ai_addrlen)){
                SSL *s=SSL_new(ctx);
                SSL_set_fd(s,fd);
                SSL_set1_host(s,"gateway");
                reply::offer(s,share::enabled());
                if(SSL_connect(s)==1)work(s,cores,ctx,a);
                else ERR_print_errors_fp(stderr);
                SSL_free(s);
            }
            close(fd);
        }
        this_thread::sleep_for(chrono::milliseconds(400));
    }
}
#endif
