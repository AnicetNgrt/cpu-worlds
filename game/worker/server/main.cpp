#include "../core.h"
#include "maps.hpp"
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
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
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
#include <omp.h>
#include "memory-keeper.hpp"
#include "../render/retirement.hpp"
#ifdef PERI_NATIVE
#include "native.hpp"
#include "live-rattle.hpp"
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
// A thread's stack holds its thread_local tables too, 5 MB of the usual 8, and a deep call in the rest ends the program. Room for both, taken only where it is used.
static const int stackRoom=[]{pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,size_t(64)<<20);const int bad=pthread_setattr_default_np(&a);pthread_attr_destroy(&a);return bad;}();
static uint32_t us(Clock::time_point t){return chrono::duration_cast<chrono::microseconds>(Clock::now()-t).count();}
static_assert(sizeof(Camera)==736 && offsetof(Camera,nearBody)==708 && offsetof(Camera,nearEye)==712);
#include "frame-state.hpp"
#include "world.hpp"
#include "puller.hpp"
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
    int refused=0;                       // times in a row that the gateway ended the connection at once: it does not know this machine's key (yet)
    for(;;){
        // The next version of the gateway takes a running worker over by writing its port here and ending the connection.
        std::string port=argv[2];
        std::ifstream("gateway")>>port;
        if(getaddrinfo(argv[1],port.c_str(),&hints,&addrs))addrs=nullptr;
        for(auto* a=addrs;a;a=a->ai_next){
            int fd=socket(a->ai_family,SOCK_STREAM,0);
            if(fd<0)continue;
            int one=1;
            setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));
            puller::knock(fd,61); // a way that is cut for less than a minute: the pictures go on with the state of the world that is here
            if(puller::reach(fd,a->ai_addr,a->ai_addrlen,{10,0})){
                SSL *s=SSL_new(ctx);
                SSL_set_fd(s,fd);
                SSL_set1_host(s,"gateway");
                if(SSL_connect(s)==1){
                    const auto begun=chrono::steady_clock::now();
                    puller::work(s,cores);
                    refused=chrono::steady_clock::now()-begun<chrono::seconds(2)?refused+1:0;
                }
                else ERR_print_errors_fp(stderr);
                SSL_free(s);
            }
            close(fd);
        }
        if(addrs)freeaddrinfo(addrs);
        this_thread::sleep_for(chrono::milliseconds(refused?min(30000,1000<<min(refused-1,5)):400));
    }
}
