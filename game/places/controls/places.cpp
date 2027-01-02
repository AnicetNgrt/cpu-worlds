// Dispatcher, see civ-places.hpp. The table of copies is written by link-places.py.
#include "civ-places.hpp"
#include "civ-settings.hpp"
#include "civ-city-v9.hpp"
#include "civ-city-v10.hpp"
#include "civ-dusk.hpp"
#include "civ-penumbra.hpp"
#include "screen-size.hpp"
#include "screen-size.hpp"
#include <algorithm>
#include <chrono>
#include <csetjmp>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>
#include <vector>
#include <functional>
#include <unistd.h>
#include <cerrno>
#include <array>
#include <cmath>
#include <cstdint>
#include <type_traits>
#include <openssl/evp.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

struct CivCopy {const char* name;int version;void *prepare,*trace,*veils,*shadow,*touch,*lamps,*chart,*middle,*blocked,*shaded,*lampsIn,*openTo,*lampShade,*points,*distant,*air,*taken,*lightOnly,*lightSize,*shares,*emitterBounds,*traceEmission,*lampsAt,*hasLampsAt;};
extern const CivCopy civCopies[];extern const int civCopyCount;extern const int civCopyWide;      // functions per place in the table: an older link-places.py has no such name and does not link, one with another number stops below
extern "C" __attribute__((weak)) void peri_civ_open(const double* at,double* share);      // the renderer: civ-city-draw.hpp
namespace civcity {
inline namespace v11 {struct View {int place;std::shared_ptr<const void> own;float rise=1;bool far=false;float zoom=1;float share=-1;};}
namespace {
struct Place {std::string name,folder;int copy=-1,body=0;std::map<std::string,std::string> set;double middle[3]{},half=1500;bool ready=false;std::shared_ptr<void> kept[2];std::string light;bool lit=false,mirrorsModel=false;int twin=-1;double from=0;};
struct All {bool listed=false,bad=false;std::vector<Place> place;std::vector<int> ofCopy;std::string said;std::atomic<bool> done{false},good{false};};
All& all(){
    static All* const a=[]{if(civCopyWide!=int((sizeof(CivCopy)-offsetof(CivCopy,prepare))/sizeof(void*))){std::fprintf(stderr,"PERI_CIV: places-table.cpp has %d functions per place, civ-places.cpp expects %d: link-places.py is of another version\n",civCopyWide,int((sizeof(CivCopy)-offsetof(CivCopy,prepare))/sizeof(void*)));std::exit(9);}auto* a=new All;a->ofCopy.assign(civCopyCount,-1);const char* file=::getenv("PERI_CIV_PLACES");
        if(!file||!*file){Place p;p.name="environment";p.copy=0;if(const char* b=::getenv("PERI_CIV_BODY"))p.body=std::atoi(b);if(p.body<0||p.body>4){std::fprintf(stderr,"PERI_CIV: no body %d\n",p.body);std::exit(9);}a->ofCopy[0]=0;a->place.push_back(p);return a;}
        a->listed=true;std::ifstream in(file);if(!in){a->bad=true;a->said+=std::string("cannot read ")+file+"\n";return a;}
        const std::string base=peri::civ::folderOf(file);std::string line;
        std::vector<Place> lights;while(std::getline(in,line)){
            {char n_[128]="",f_[512]="";int b_=0;double w_=0;if(std::sscanf(line.c_str(),"light %127s %511s %d %lf",n_,f_,&b_,&w_)>=3){Place p;p.from=w_;p.name=n_;p.light=f_[0]=='/'?std::string(f_):base+"/"+f_;p.body=b_;lights.push_back(std::move(p));continue;}}
            Place p;if(!peri::civ::placeLine(line,base,p.name,p.folder))continue;
            for(int i=0;i<civCopyCount;++i)if(p.name==civCopies[i].name)p.copy=i;
            if(p.copy<0||a->ofCopy[p.copy]>=0){a->bad=true;a->said+=p.name+": no program for it, or listed twice\n";continue;}
            if(!peri::civ::settingsOf(p.folder,p.set)){a->bad=true;a->said+=p.name+": no settings.txt\n";continue;}
            if(p.set.count("PERI_CIV_BODY"))p.body=std::atoi(p.set["PERI_CIV_BODY"].c_str());if(p.set.count("PERI_PLACE_HALF"))p.half=std::atof(p.set["PERI_PLACE_HALF"].c_str());
            a->ofCopy[p.copy]=int(a->place.size());a->place.push_back(p);
        }
        int host=-1;for(int i=0;i<civCopyCount;++i)if(!std::strcmp(civCopies[i].name,"lights")&&civCopies[i].lightOnly)host=i;const size_t real=a->place.size();
        if(!lights.empty()&&host<0)a->said+="no program for towns as light only\n";
        else for(Place& p:lights){
            // A compiled place supplies its own visible lamps, room lights,
            // shadows and reflected light at every distance. An old sibling
            // file can name a light that has since moved or disappeared.
            // Keep separately authored light-only regions as self-contained
            // sources when no surface programme supplies that place.
            bool modeled=false;
            for(size_t i=0;i<real;++i){
                const auto& q=a->place[i];
                if(q.name==p.name&&q.body==p.body){modeled=true;break;}
            }
            // Keep its package validation and readiness accounting intact.
            // No second lighting path may draw a copy of the same model.
            p.mirrorsModel=modeled;
            p.copy=host;a->place.push_back(p);
        }
        return a;}();
    return *a;
}
// What belongs to one place never comes from the environment when places are listed.
bool own(const char* n){for(const char* q:{"PERI_CIV_PLACE","PERI_CIV_EXTRA","PERI_CIV_BODY","PERI_CIV_WORKS","PERI_CIV_BEDS","PERI_CIV_CRAFTS","PERI_CIV_STONE","PERI_CIV_FRESH","PERI_CIV_FRESHFILE","PERI_CIV_HEARTFILE","PERI_CIV_TOWNWORKS","PERI_ROCK_RECORD","PERI_ROCK_GLOW"})if(!std::strcmp(n,q))return true;return false;}
// Cost and safety are decided once for all places: here the environment wins over a place's own file.
const char* const common[]={"PERI_CIV_STORE","PERI_CIV_SUNLIST","PERI_CIV_OPEN","PERI_CIV_SUN","PERI_CIV_MORE","PERI_CIV_LAMPRAY","PERI_CIV_LAMPKEEP","PERI_CIV_LAMPTEST","PERI_CIV_CHECK","PERI_CIV_TURN","PERI_CIV_EVEN","PERI_CIV_LAMPAIM","PERI_CIV_LAMPRULE","PERI_CIV_CLEAR","PERI_CIV_FAR"};
bool ruled(const char* n){for(const char* q:common)if(!std::strcmp(n,q))return true;return false;}
const char* look(const Place& p,const char* n){const All& a=all();
    // A modeled fixture owns its angular footprint through its tracer.
    // The old dot path both faded that body and added its own halo.
    // Standalone light-only regions still have their original source.
    if(p.copy>=0&&p.light.empty()&&civCopies[p.copy].emitterBounds&&
       civCopies[p.copy].traceEmission&&(!std::strcmp(n,"PERI_CIV_POINTS")||
       !std::strcmp(n,"PERI_CIV_POINTVIEW")||!std::strcmp(n,"PERI_CIV_LAMPPOINTS")))return "0";
    if(!a.listed)return ::getenv(n);
    if(allWorlds()&&!std::strcmp(n,"PERI_CIV_REACH"))return "1e10";      // the size in the picture decides, never metres
    if(several()&&!std::strcmp(n,"PERI_CIV_REACH")){const auto i=p.set.find(n);return i!=p.set.end()&&std::atof(i->second.c_str())>5e5?i->second.c_str():"500000";}
    if(ruled(n))if(const char* e=(::getenv)(n)){
    const auto i=p.set.find(n);if(i!=p.set.end()&&(!std::strcmp(n,"PERI_CIV_OPEN")||!std::strcmp(n,"PERI_CIV_SUN")||!std::strcmp(n,"PERI_CIV_MORE"))&&std::atoi(i->second.c_str())<std::atoi(e))return i->second.c_str();      // a place may be cheaper than the common setting, never dearer
    return e;}const auto i=p.set.find(n);return i!=p.set.end()?i->second.c_str():own(n)?nullptr:(::getenv)(n);}
thread_local std::jmp_buf* back=nullptr;
// This drawn place hands its own light over to its light file: the camera is far enough from it.
static bool byPixels(){static const bool on=[]{const char* q=::getenv("PERI_CIV_LIGHTPIXELS");return (q&&*q=='1')||peri::screen::by("light");}();return on;}
bool fades(const Camera& c,const Place& p){if(p.twin<0)return false;const Place& l=all().place[size_t(p.twin)];if(!l.lit)return false;if(byPixels())return true;double d=0;for(int k=0;k<3;++k){const double q=c.nearEye[k]*1e6-l.middle[k];d+=q*q;}return (std::sqrt(d)+l.half)*sight(c)>25000;}

int darkness(){static const int k=[]{const char* q=::getenv("PERI_CIV_POINTDARK");return q?std::atoi(q):0;}();return k;}
const CivCopy& of(const View& v){return civCopies[all().place[v.place].copy];}
const void* in(const View& v){return v.own.get();}
size_t memory(){long pages=0,x=0;if(std::FILE* f=std::fopen("/proc/self/statm","r")){if(std::fscanf(f,"%ld %ld",&x,&pages)!=2)pages=0;std::fclose(f);}return size_t(pages)*size_t(sysconf(_SC_PAGESIZE))>>20;}
bool build(Place& p,int k){                                     // no exit from inside a place may end the program: longjmp leaves its half-built things alone, nobody touches them again
    std::jmp_buf here;back=&here;
    if(setjmp(here)){back=nullptr;return false;}
    try{
        const CivCopy& c=civCopies[p.copy];if(!((bool(*)(double(&)[3]))c.middle)(p.middle)){back=nullptr;return false;}
        const double r=std::sqrt(p.middle[0]*p.middle[0]+p.middle[1]*p.middle[1]+p.middle[2]*p.middle[2]),u[3]={p.middle[0]/r,p.middle[1]/r,p.middle[2]/r};
        double s[3]={std::abs(u[1])<.9?u[2]:0,std::abs(u[1])<.9?0:-u[2],std::abs(u[1])<.9?-u[0]:u[1]};const double l=std::sqrt(s[0]*s[0]+s[1]*s[1]+s[2]*s[2]);for(double& q:s)q/=l;
        Camera q{};q.w=64;q.h=32;q.time=20297;q.tanHalf=.55f;q.nearBody=p.body;for(int i=0;i<3;++i)q.nearEye[i]=(p.middle[i]+u[i]*300)*1e-6;
        q.up={float(u[0]),float(u[1]),float(u[2])};q.forward={float(s[0]),float(s[1]),float(s[2])};q.right={float(u[1]*s[2]-u[2]*s[1]),float(u[2]*s[0]-u[0]*s[2]),float(u[0]*s[1]-u[1]*s[0])};
        const float a[3]={float(u[0]*.7+s[0]*.714),float(u[1]*.7+s[1]*.714),float(u[2]*.7+s[2]*.714)},b[3]={float(u[0]*.7-s[0]*.714),float(u[1]*.7-s[1]*.714),float(u[2]*.7-s[2]*.714)};
        typedef std::shared_ptr<const void>(*Make)(const Camera&,const float*,const float*,float,float);const auto v=((Make)c.prepare)(q,a,b,.0046f,.0046f);(void)v;(void)k;      // people, craft, means of materials
    }catch(const std::exception& e){{static std::mutex m;std::lock_guard<std::mutex> hold(m);all().said+=p.name+": "+e.what()+"\n";}back=nullptr;return false;}
    back=nullptr;return true;
}
template<class Old>void takeOld(const Old& a,Hits& b){
#define ONE(m) std::memcpy(b.m,a.m,sizeof b.m);static_assert(sizeof b.m==sizeof a.m);
    ONE(t)ONE(flat)ONE(normal)ONE(colour)ONE(glow)ONE(rough)ONE(metal)ONE(height)ONE(main)ONE(second)ONE(sky)ONE(bounce)ONE(around)ONE(beyond)ONE(lift)ONE(shift)
    ONE(share)ONE(variance)ONE(edge)ONE(edgeMain)ONE(edgeSecond)ONE(toward)ONE(mirror)ONE(mirrorAround)ONE(mirrorLit)ONE(day)ONE(sunIn)ONE(pane)ONE(paneT)ONE(paneN)ONE(paneMain)ONE(paneSecond)ONE(paneMirror)
#undef ONE
    for(int i=0;i<most;++i){b.skySeen[i]=b.landSeen[i]=1;if(std::signbit(a.lift[i])){b.bare[i]=a.lift[i];b.lift[i]=0;}}      // below 0: see civ-piece.hpp
}
}
inline namespace v11 {
unsigned trace(const View& v,const Rays& r,int lanes,Hits& h);
// PERI_CIV_MAINPLACE=1. Which of the places in the picture fills most of it. Once per program each place is measured from above (4096 rays down, rings that close up towards its middle);
// a picture then only adds up how large those pieces of the place look from its camera: no rays, no waiting, and the sums change smoothly with the camera. -1: no choice to make.
struct Seen {struct Piece {double at[3],out[3],area;};std::vector<Piece> piece;double size=0,core=0;};
static std::vector<Seen>& seenPlaces(){static std::vector<Seen> a;return a;}
// core: the radius that holds 95 % of what stands there, so that one mast far out does not make a town large.
static void coreOf(const Place& p,Seen& mine){
    std::vector<std::pair<double,double>> far;double sum=0;for(const auto& q:mine.piece){double m=0;for(int k=0;k<3;++k)m+=(q.at[k]-p.middle[k])*(q.at[k]-p.middle[k]);far.push_back({std::sqrt(m),q.area});sum+=q.area;}
    std::sort(far.begin(),far.end());double got=0;for(const auto& q:far){got+=q.second;mine.core=q.first;if(got>=.95*sum)break;}
}

// Only POD geometry derived from the fixed visiting camera. Never store a View, an
// address, an opaque allocation, or a pixel. Replacing a record evicts the old key.
namespace derived49 {
using Signature=std::array<unsigned char,32>;
struct Digest {
    EVP_MD_CTX* ctx=EVP_MD_CTX_new();
    bool ok=ctx&&EVP_DigestInit_ex(ctx,EVP_sha256(),nullptr)==1;
    Digest()=default;
    Digest(const Digest&)=delete;
    ~Digest(){EVP_MD_CTX_free(ctx);}
    void add(const void* s,size_t n){if(ok&&n)ok=EVP_DigestUpdate(ctx,s,n)==1;}
    template<class T> void scalar(const T& x){
        static_assert(std::is_trivially_copyable<T>::value);
        add(&x,sizeof x);
    }
    void text(const char* x){
        const size_t n=x?std::strlen(x):0;
        scalar(n);if(x)add(x,n);
    }
    bool finish(Signature& result){
        unsigned n=0;
        return ok&&EVP_DigestFinal_ex(ctx,result.data(),&n)==1&&n==result.size();
    }
};
struct Descriptor {
    int fd;
    explicit Descriptor(int n):fd(n){}
    ~Descriptor(){if(fd>=0)::close(fd);}
    Descriptor(const Descriptor&)=delete;
};
static int directory(){
    char path[112];std::snprintf(path,sizeof path,"/var/tmp/peri-town-index-v1-%lu",
                                static_cast<unsigned long>(::geteuid()));
    if(::mkdir(path,0700)<0&&errno!=EEXIST)return -1;
    int d=::open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(d<0)return -1;
    struct stat s{};
    if(::fstat(d,&s)!=0||s.st_uid!=::geteuid()||(s.st_mode&07777)!=0700){
        ::close(d);return -1;
    }
    return d;
}
static bool transfer(int file,void* at,size_t n,bool writing){
    auto* p=static_cast<unsigned char*>(at);
    while(n){
        const ssize_t got=writing ? ::write(file,p,n) : ::read(file,p,n);
        if(got<0&&errno==EINTR)continue;
        if(got<=0)return false;
        p+=size_t(got);n-=size_t(got);
    }
    return true;
}
struct Record {
    Signature key{},seal{};
    uint64_t count=0;
    double size=0,core=0;
};
static_assert(sizeof(Record)==88&&sizeof(Seen::Piece)==56);
static_assert(std::is_trivially_copyable<Seen::Piece>::value);
static bool sign(const Record& row,const Seen& town,Signature& result){
    Digest hash;
    hash.scalar(row.key);hash.scalar(row.count);hash.scalar(row.size);hash.scalar(row.core);
    hash.add(town.piece.data(),town.piece.size()*sizeof(Seen::Piece));
    return hash.finish(result);
}
struct Cache {
    int fd=-1;
    char name[48]{};
    Signature key{};
    Cache(int index,const Place& p){
        // The release planner's public geometry mark covers the map files and river.
        // Leave the non-release photo tools and unmarked inputs on the old path.
        const char* mark=::getenv("PERI_PLACES");
        if(!mark||std::strlen(mark)!=16||std::strspn(mark,"0123456789abcdef")!=16
           ||!all().listed||index<0||index>=64||p.copy<0||p.name.empty())return;
        Digest hash;
        hash.text("footprint-v1;4096;8;20297");
        hash.text("f8f633552c348fc7994fb6e769242bd8fcb73443eb9c0ed06246519e53c4bb04");hash.text("d2d68f412e6dc70858c1dade8db28bde99dc3a81c89e93230f109feb8458a78f");hash.text(mark);
        hash.scalar(index);hash.scalar(p.copy);hash.scalar(p.middle);
        hash.scalar(p.body);hash.scalar(p.half);hash.text(p.name.c_str());
        // Already parsed per-town inputs. Only the digest reaches disk.
        for(const auto& item:p.set){hash.text(item.first.c_str());hash.text(item.second.c_str());}
        // Bind effective renderer choices, including the common overrides in look().
        static const char* const names[]={
            "PERI_CIV_AFLOAT",
            "PERI_CIV_AFLOAT_TEST",
            "PERI_CIV_AGED",
            "PERI_CIV_AHEADPOOL",
            "PERI_CIV_AIR",
            "PERI_CIV_AVERAGESFILE",
            "PERI_CIV_AVERAGESWRITE",
            "PERI_CIV_BARE",
            "PERI_CIV_BARFRONT",
            "PERI_CIV_BATH",
            "PERI_CIV_BAYFRONT",
            "PERI_CIV_BEDDAMP",
            "PERI_CIV_BEDLIST",
            "PERI_CIV_BEDS",
            "PERI_CIV_BEDTIMES",
            "PERI_CIV_BESIDE",
            "PERI_CIV_BLOCKS",
            "PERI_CIV_BODY",
            "PERI_CIV_BODYSEARCH",
            "PERI_CIV_BODYSMOOTH",
            "PERI_CIV_BONDED",
            "PERI_CIV_BOXES",
            "PERI_CIV_BRIDGEFLOOR",
            "PERI_CIV_BURNERS",
            "PERI_CIV_BURNFEW",
            "PERI_CIV_BYTES",
            "PERI_CIV_CABLE",
            "PERI_CIV_CALM",
            "PERI_CIV_CALMPANE",
            "PERI_CIV_CALMPARTS",
            "PERI_CIV_CALMSTONE",
            "PERI_CIV_CARLAMPS",
            "PERI_CIV_CARLIGHT",
            "PERI_CIV_CARS",
            "PERI_CIV_CARTEST",
            "PERI_CIV_CARTLAMPS",
            "PERI_CIV_CARTS",
            "PERI_CIV_CARVED",
            "PERI_CIV_CARVEDAREA",
            "PERI_CIV_CARVEDBEAM",
            "PERI_CIV_CARVEDBEDDING",
            "PERI_CIV_CARVEDLIGHT",
            "PERI_CIV_CARVEDROOMS",
            "PERI_CIV_CAUSELEAN",
            "PERI_CIV_CELL",
            "PERI_CIV_CHECK",
            "PERI_CIV_CHIPS",
            "PERI_CIV_CLEAR",
            "PERI_CIV_CLIMB",
            "PERI_CIV_CLOSE",
            "PERI_CIV_CLOSED",
            "PERI_CIV_CLOSED_FROM",
            "PERI_CIV_CLOSE_PARTS",
            "PERI_CIV_CLOTHSIGN",
            "PERI_CIV_CLOUDLAMPS",
            "PERI_CIV_COATS",
            "PERI_CIV_CONTACT",
            "PERI_CIV_COOLING",
            "PERI_CIV_COPING",
            "PERI_CIV_CRAFTS",
            "PERI_CIV_CROWDONCE",
            "PERI_CIV_CROWDWIDE",
            "PERI_CIV_CRUMBS",
            "PERI_CIV_CUTGRID",
            "PERI_CIV_CUTLIFT",
            "PERI_CIV_CUTLIGHT",
            "PERI_CIV_CUTWALK",
            "PERI_CIV_DAYLAMPS",
            "PERI_CIV_DAYPOWER",
            "PERI_CIV_DAYROOMS",
            "PERI_CIV_DAYSKY",
            "PERI_CIV_DEEPCUT",
            "PERI_CIV_DISTRICT",
            "PERI_CIV_DOORHOURS",
            "PERI_CIV_DOORROOM",
            "PERI_CIV_DOORS",
            "PERI_CIV_DOORSILL",
            "PERI_CIV_DRESSED",
            "PERI_CIV_DUSK",
            "PERI_CIV_EDGE",
            "PERI_CIV_EDGEWALL",
            "PERI_CIV_EDGEWALLS",
            "PERI_CIV_EMBER",
            "PERI_CIV_EVEN",
            "PERI_CIV_EVENFILL",
            "PERI_CIV_EVENWIDTH",
            "PERI_CIV_EXTRA",
            "PERI_CIV_FAR",
            "PERI_CIV_FARFINE",
            "PERI_CIV_FARFROM",
            "PERI_CIV_FARGLOW",
            "PERI_CIV_FARGLOW_LIST",
            "PERI_CIV_FARGLOW_LOG",
            "PERI_CIV_FARLATER",
            "PERI_CIV_FARLIT",
            "PERI_CIV_FARLOOK",
            "PERI_CIV_FARMAP",
            "PERI_CIV_FARMEAN",
            "PERI_CIV_FARMEAN_SIZE",
            "PERI_CIV_FARNEAR",
            "PERI_CIV_FARREACH",
            "PERI_CIV_FARSHADE",
            "PERI_CIV_FARSTEP",
            "PERI_CIV_FARTOWN",
            "PERI_CIV_FARWINDOWS",
            "PERI_CIV_FIELD",
            "PERI_CIV_FINE",
            "PERI_CIV_FINEFILM",
            "PERI_CIV_FINESTONE",
            "PERI_CIV_FINSTONE",
            "PERI_CIV_FLOODGRID",
            "PERI_CIV_FLUSH",
            "PERI_CIV_FLYING",
            "PERI_CIV_FOLDS",
            "PERI_CIV_FORMFIRST",
            "PERI_CIV_FORMSAHEAD",
            "PERI_CIV_FORMSUN",
            "PERI_CIV_FRESH",
            "PERI_CIV_FRESHFILE",
            "PERI_CIV_FRONT",
            "PERI_CIV_FRONTS",
            "PERI_CIV_FROST",
            "PERI_CIV_FURROW",
            "PERI_CIV_GARDEN",
            "PERI_CIV_GARDENBODIES",
            "PERI_CIV_GIVEWAY",
            "PERI_CIV_GLASSBODY",
            "PERI_CIV_GLASSLIGHT",
            "PERI_CIV_GLOWEVEN",
            "PERI_CIV_GLOWRAYS",
            "PERI_CIV_GLOWS",
            "PERI_CIV_GLOWSUM",
            "PERI_CIV_GLOWS_MAKE",
            "PERI_CIV_GREATS",
            "PERI_CIV_GROUND",
            "PERI_CIV_GUESTLIGHT",
            "PERI_CIV_GUTTERSTONE",
            "PERI_CIV_HEADSTORE",
            "PERI_CIV_HEADSTORE_CHECK",
            "PERI_CIV_HEADSTORE_MB",
            "PERI_CIV_HEADSTORE_SAY",
            "PERI_CIV_HEARTFILE",
            "PERI_CIV_HELD",
            "PERI_CIV_HEWN",
            "PERI_CIV_HOLDALL",
            "PERI_CIV_HOLO",
            "PERI_CIV_HOMEFOLK",
            "PERI_CIV_HOMELIGHT",
            "PERI_CIV_HOMEWIN",
            "PERI_CIV_HOODCUT",
            "PERI_CIV_HOUR",
            "PERI_CIV_HOURS",
            "PERI_CIV_HOUSE",
            "PERI_CIV_HOUSEFRONT",
            "PERI_CIV_HULL",
            "PERI_CIV_HULLGEAR",
            "PERI_CIV_HULLLIGHT",
            "PERI_CIV_HULLMARKET",
            "PERI_CIV_HULLNIGHT",
            "PERI_CIV_HULLPLAN",
            "PERI_CIV_HULLPLATE",
            "PERI_CIV_HULLS",
            "PERI_CIV_HULLWEAR",
            "PERI_CIV_JOINTS",
            "PERI_CIV_JOINTSHARE",
            "PERI_CIV_JOINTS_COUNT",
            "PERI_CIV_KEELROOM",
            "PERI_CIV_KERB",
            "PERI_CIV_KERBBENDS",
            "PERI_CIV_KERBEDGE",
            "PERI_CIV_KERBJOIN",
            "PERI_CIV_KERBMAT",
            "PERI_CIV_KERBSTONES",
            "PERI_CIV_LAKE",
            "PERI_CIV_LAKE512",
            "PERI_CIV_LAKECONE",
            "PERI_CIV_LAKEEVEN",
            "PERI_CIV_LAKEFAINT",
            "PERI_CIV_LAKEFIT",
            "PERI_CIV_LAKEFITSHOW",
            "PERI_CIV_LAKEGRID",
            "PERI_CIV_LAKELAMPS",
            "PERI_CIV_LAKELEAST",
            "PERI_CIV_LAKEMORE",
            "PERI_CIV_LAKEMOVE",
            "PERI_CIV_LAKENEED",
            "PERI_CIV_LAKEPEEK",
            "PERI_CIV_LAKESTORE",
            "PERI_CIV_LAKETHIN",
            "PERI_CIV_LAKETILES",
            "PERI_CIV_LAMPAIM",
            "PERI_CIV_LAMPBACK",
            "PERI_CIV_LAMPBACK_BAKE",
            "PERI_CIV_LAMPBACK_BAKEEYES",
            "PERI_CIV_LAMPBACK_BAKERAYS",
            "PERI_CIV_LAMPBACK_BURNOLD",
            "PERI_CIV_LAMPBACK_CHECK",
            "PERI_CIV_LAMPBACK_COARSE",
            "PERI_CIV_LAMPBACK_COARSEFROM",
            "PERI_CIV_LAMPBACK_ENOUGH",
            "PERI_CIV_LAMPBACK_FAR",
            "PERI_CIV_LAMPBACK_FILE",
            "PERI_CIV_LAMPBACK_LEAST",
            "PERI_CIV_LAMPBACK_LOG",
            "PERI_CIV_LAMPBACK_LOW",
            "PERI_CIV_LAMPBACK_MB",
            "PERI_CIV_LAMPBACK_PART",
            "PERI_CIV_LAMPBACK_PARTS",
            "PERI_CIV_LAMPBACK_PIXELS",
            "PERI_CIV_LAMPBACK_RAYS",
            "PERI_CIV_LAMPBACK_SPOTRAYS",
            "PERI_CIV_LAMPBACK_STEP",
            "PERI_CIV_LAMPBACK_TURN",
            "PERI_CIV_LAMPBACK_TWICE",
            "PERI_CIV_LAMPBESIDE",
            "PERI_CIV_LAMPCAGE",
            "PERI_CIV_LAMPDAY",
            "PERI_CIV_LAMPDUSK",
            "PERI_CIV_LAMPDUSK_OWN",
            "PERI_CIV_LAMPFAN",
            "PERI_CIV_LAMPFAR",
            "PERI_CIV_LAMPFORM",
            "PERI_CIV_LAMPFORMS",
            "PERI_CIV_LAMPGAIN",
            "PERI_CIV_LAMPGRAIN",
            "PERI_CIV_LAMPHOOD",
            "PERI_CIV_LAMPKEEP",
            "PERI_CIV_LAMPKIND",
            "PERI_CIV_LAMPLIST",
            "PERI_CIV_LAMPLUX",
            "PERI_CIV_LAMPONE",
            "PERI_CIV_LAMPPOINTS",
            "PERI_CIV_LAMPPOST",
            "PERI_CIV_LAMPPROOF",
            "PERI_CIV_LAMPRAY",
            "PERI_CIV_LAMPREST",
            "PERI_CIV_LAMPREUSE",
            "PERI_CIV_LAMPRULE",
            "PERI_CIV_LAMPS",
            "PERI_CIV_LAMPSHELL",
            "PERI_CIV_LAMPSIGHT",
            "PERI_CIV_LAMPSOFT",
            "PERI_CIV_LAMPSOUT",
            "PERI_CIV_LAMPSTRETCH",
            "PERI_CIV_LAMPSUNS",
            "PERI_CIV_LAMPTEST",
            "PERI_CIV_LAMPTOP",
            "PERI_CIV_LAMPWIDE",
            "PERI_CIV_LANDHID",
            "PERI_CIV_LANE",
            "PERI_CIV_LANES",
            "PERI_CIV_LAPFIT",
            "PERI_CIV_LATE",
            "PERI_CIV_LAVABACK",
            "PERI_CIV_LEAFLIGHT",
            "PERI_CIV_LEAN",
            "PERI_CIV_LETGO",
            "PERI_CIV_LIE",
            "PERI_CIV_LIGHTGROUP",
            "PERI_CIV_LIGHTMAKE",
            "PERI_CIV_LIGHTPIXELS",
            "PERI_CIV_LIGHTPOINTS",
            "PERI_CIV_LIMED",
            "PERI_CIV_LIVEDIN",
            "PERI_CIV_LOFTBOX",
            "PERI_CIV_LONGSHADE",
            "PERI_CIV_LOOKFAR",
            "PERI_CIV_LOOKONCE",
            "PERI_CIV_LOOKS",
            "PERI_CIV_LOWSUN",
            "PERI_CIV_LOWYARDS",
            "PERI_CIV_MAINPLACE",
            "PERI_CIV_MARKET",
            "PERI_CIV_MEANS",
            "PERI_CIV_MEANSFILE",
            "PERI_CIV_MEANSWRITE",
            "PERI_CIV_MEETFAST",
            "PERI_CIV_MEMLIST",
            "PERI_CIV_MIRROR",
            "PERI_CIV_MIRRORGLOW",
            "PERI_CIV_MIRROR_RAYS",
            "PERI_CIV_MIXES",
            "PERI_CIV_MOON",
            "PERI_CIV_MORE",
            "PERI_CIV_MYBEDS",
            "PERI_CIV_NARROWBED",
            "PERI_CIV_NATURE",
            "PERI_CIV_NEAREND",
            "PERI_CIV_NEARSLIM",
            "PERI_CIV_NEWHOUSES",
            "PERI_CIV_NIGHT",
            "PERI_CIV_NIGHTCLOTH",
            "PERI_CIV_NOKERB",
            "PERI_CIV_NOSEAM",
            "PERI_CIV_NOVEIL",
            "PERI_CIV_ONCE",
            "PERI_CIV_ONEKIT",
            "PERI_CIV_OPEN",
            "PERI_CIV_OPENFAR",
            "PERI_CIV_OPENWALLS",
            "PERI_CIV_OPENYARDS",
            "PERI_CIV_OPEN_PLACE",
            "PERI_CIV_OWNAXIS",
            "PERI_CIV_OWNSEEN",
            "PERI_CIV_PANEDAY",
            "PERI_CIV_PANELAMP",
            "PERI_CIV_PANES",
            "PERI_CIV_PANETONE",
            "PERI_CIV_PARKED",
            "PERI_CIV_PARTTREE",
            "PERI_CIV_PAST",
            "PERI_CIV_PATINA",
            "PERI_CIV_PATTERN",
            "PERI_CIV_PAVEWIDE",
            "PERI_CIV_PAVEWORN",
            "PERI_CIV_PEOPLE",
            "PERI_CIV_PEOPLECOLOUR",
            "PERI_CIV_PEOPLELAMPS",
            "PERI_CIV_PEOPLELOOK",
            "PERI_CIV_PLACE",
            "PERI_CIV_PLACES",
            "PERI_CIV_PLAIN",
            "PERI_CIV_PLANETSHINE",
            "PERI_CIV_PLANETWHITE",
            "PERI_CIV_PLASTER",
            "PERI_CIV_PLOTS",
            "PERI_CIV_POINTCLOCK",
            "PERI_CIV_POINTCROWD",
            "PERI_CIV_POINTDARK",
            "PERI_CIV_POINTDUMP",
            "PERI_CIV_POINTFILE",
            "PERI_CIV_POINTGLOW",
            "PERI_CIV_POINTLIST",
            "PERI_CIV_POINTMAKE",
            "PERI_CIV_POINTRAYS",
            "PERI_CIV_POINTS",
            "PERI_CIV_POINTSOFT",
            "PERI_CIV_POINTTREE",
            "PERI_CIV_POINTVIEW",
            "PERI_CIV_POINTWHITE",
            "PERI_CIV_POINTWIDE",
            "PERI_CIV_PREPARE",
            "PERI_CIV_PREPAREFIRST",
            "PERI_CIV_PREPAREWIDE",
            "PERI_CIV_PRINTS",
            "PERI_CIV_PROBE",
            "PERI_CIV_PROPS",
            "PERI_CIV_QUAYS",
            "PERI_CIV_QUAYWALL",
            "PERI_CIV_QUAY_HOIST",
            "PERI_CIV_QUAY_HOMES",
            "PERI_CIV_QUAY_LIST",
            "PERI_CIV_RAYFILL",
            "PERI_CIV_REACH",
            "PERI_CIV_REALSHOPS",
            "PERI_CIV_REBOUND",
            "PERI_CIV_RIMBACK",
            "PERI_CIV_RIMBEAM",
            "PERI_CIV_RIMDUSK",
            "PERI_CIV_RIMFAR",
            "PERI_CIV_RIMGLINT",
            "PERI_CIV_RIMLAMPS",
            "PERI_CIV_RIMLAST",
            "PERI_CIV_RIMOVER",
            "PERI_CIV_RIMPANE",
            "PERI_CIV_RIMSOFT",
            "PERI_CIV_RIMWALL",
            "PERI_CIV_ROCK",
            "PERI_CIV_ROOFCOAT",
            "PERI_CIV_ROOFMIX",
            "PERI_CIV_ROOFREST",
            "PERI_CIV_ROOFTELL",
            "PERI_CIV_ROOMLIGHT",
            "PERI_CIV_ROOMS",
            "PERI_CIV_ROOMSUN",
            "PERI_CIV_SACKS",
            "PERI_CIV_SEAFAR",
            "PERI_CIV_SEAMFIT",
            "PERI_CIV_SEAMS",
            "PERI_CIV_SEASKY",
            "PERI_CIV_SEASOIL",
            "PERI_CIV_SEE",
            "PERI_CIV_SETSTEP",
            "PERI_CIV_SETT",
            "PERI_CIV_SETTCOPY",
            "PERI_CIV_SEVERAL",
            "PERI_CIV_SHADE",
            "PERI_CIV_SHADEKEEP",
            "PERI_CIV_SHELLMIX",
            "PERI_CIV_SHIPROOM",
            "PERI_CIV_SHOES",
            "PERI_CIV_SHOPFOLK",
            "PERI_CIV_SHOPGOODS",
            "PERI_CIV_SHOPHOURS",
            "PERI_CIV_SHOPLAMP",
            "PERI_CIV_SHOPLIGHT",
            "PERI_CIV_SHOPSAY",
            "PERI_CIV_SHORE",
            "PERI_CIV_SHRINE",
            "PERI_CIV_SHRINELAMP",
            "PERI_CIV_SHUTDOORS",
            "PERI_CIV_SIGNS",
            "PERI_CIV_SIGNSTORE",
            "PERI_CIV_SILLPLANTS",
            "PERI_CIV_SILLPOTS",
            "PERI_CIV_SILLTROUGH",
            "PERI_CIV_SITE",
            "PERI_CIV_SKIRT",
            "PERI_CIV_SKYHALF",
            "PERI_CIV_SKYSETS",
            "PERI_CIV_SKYTENT",
            "PERI_CIV_SLABSTRAIGHT",
            "PERI_CIV_SLIM",
            "PERI_CIV_SLOPEFILE",
            "PERI_CIV_SLOPES",
            "PERI_CIV_SMALL",
            "PERI_CIV_SMALLBRIDGES",
            "PERI_CIV_SMALLSTONE",
            "PERI_CIV_SNOW",
            "PERI_CIV_SOFTGROUP",
            "PERI_CIV_SOFTGROUP_SIZE",
            "PERI_CIV_SOFTKERB",
            "PERI_CIV_SOFTSKY",
            "PERI_CIV_SOFTTEST",
            "PERI_CIV_SOFTWAYS",
            "PERI_CIV_SOIL",
            "PERI_CIV_SQUAREDIRT",
            "PERI_CIV_SQUARES",
            "PERI_CIV_SQUAREWELL",
            "PERI_CIV_STAINS",
            "PERI_CIV_STAIR",
            "PERI_CIV_STALLWHEEL",
            "PERI_CIV_STARRULE",
            "PERI_CIV_STEPS",
            "PERI_CIV_STILL_IDLE",
            "PERI_CIV_STILL_MB",
            "PERI_CIV_STILL_WAIT",
            "PERI_CIV_STONE",
            "PERI_CIV_STONESIDE",
            "PERI_CIV_STORE",
            "PERI_CIV_STOREWORK",
            "PERI_CIV_STRAIGHT",
            "PERI_CIV_STRINGS",
            "PERI_CIV_STROKES",
            "PERI_CIV_STYLES",
            "PERI_CIV_SUN",
            "PERI_CIV_SUN8",
            "PERI_CIV_SUNCONE",
            "PERI_CIV_SUNDEEP",
            "PERI_CIV_SUNEDGE",
            "PERI_CIV_SUNFAN",
            "PERI_CIV_SUNGIVES",
            "PERI_CIV_SUNGIVESSAY",
            "PERI_CIV_SUNHERE",
            "PERI_CIV_SUNK",
            "PERI_CIV_SUNKEY",
            "PERI_CIV_SUNLIST",
            "PERI_CIV_SUNPRINT",
            "PERI_CIV_SUNPROBE",
            "PERI_CIV_SUNSAY",
            "PERI_CIV_SUNSET",
            "PERI_CIV_SUNSOFT",
            "PERI_CIV_SUNWIDE",
            "PERI_CIV_TEST",
            "PERI_CIV_TESTONESUN",
            "PERI_CIV_THIN",
            "PERI_CIV_THINBARS",
            "PERI_CIV_THINFACE",
            "PERI_CIV_THINFAR",
            "PERI_CIV_THINGSFILE",
            "PERI_CIV_THINGSFREE",
            "PERI_CIV_THINMAP",
            "PERI_CIV_THINREST",
            "PERI_CIV_THINSIDE",
            "PERI_CIV_THINSKY",
            "PERI_CIV_THINTWICE",
            "PERI_CIV_THINWIDE",
            "PERI_CIV_THROUGH",
            "PERI_CIV_THROWNBACK",
            "PERI_CIV_TONE",
            "PERI_CIV_TOWERDOOR",
            "PERI_CIV_TOWNPLANTS",
            "PERI_CIV_TOWNWORKS",
            "PERI_CIV_TREADS",
            "PERI_CIV_TREE8",
            "PERI_CIV_TREE8ONE",
            "PERI_CIV_TRIM",
            "PERI_CIV_TURN",
            "PERI_CIV_TURNS",
            "PERI_CIV_UNUSED",
            "PERI_CIV_WALLFOOT",
            "PERI_CIV_WALLFOUR",
            "PERI_CIV_WALLMIX",
            "PERI_CIV_WARES",
            "PERI_CIV_WARES_LIST",
            "PERI_CIV_WASH",
            "PERI_CIV_WASHBOATS",
            "PERI_CIV_WEIGH",
            "PERI_CIV_WET",
            "PERI_CIV_WHEELSHADE",
            "PERI_CIV_WIDE",
            "PERI_CIV_WIDEFORMS",
            "PERI_CIV_WIDESUN",
            "PERI_CIV_WINDOWS",
            "PERI_CIV_WINPOINTS",
            "PERI_CIV_WINSOFT",
            "PERI_CIV_WINSTOP",
            "PERI_CIV_WIRE",
            "PERI_CIV_WORKS",
            "PERI_CIV_WORKSFILE",
            "PERI_CIV_WORLDS",
            "PERI_CIV_WORNWAYS",
            "PERI_CIV_YARDEARTH",
            "PERI_CIV_YARDSTONE",
        };
        for(const char* n:names){
            const char* q=look(p,n);hash.text(n);hash.scalar(q!=nullptr);hash.text(q);
            const char* common_=::getenv(n);hash.scalar(common_!=nullptr);hash.text(common_);
        }
        if(!hash.finish(key))return;
        std::snprintf(name,sizeof name,"town-%02d.idx",index);
        fd=directory();
    }
    ~Cache(){if(fd>=0)::close(fd);}
    Cache(const Cache&)=delete;
    bool read(Seen& original)const noexcept{
        if(fd<0)return false;
        try{
            Descriptor f(::openat(fd,name,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
            struct stat s{};Record row;
            if(f.fd<0||::fstat(f.fd,&s)!=0||!S_ISREG(s.st_mode)||s.st_nlink!=1
               ||s.st_uid!=::geteuid()||(s.st_mode&07777)!=0600
               ||!transfer(f.fd,&row,sizeof row,false)||row.key!=key
               ||!row.count||row.count>4096
               ||s.st_size!=off_t(sizeof(row)+row.count*sizeof(Seen::Piece)))return false;
            Seen fresh;fresh.size=row.size;fresh.core=row.core;
            fresh.piece.resize(size_t(row.count));
            if(!transfer(f.fd,fresh.piece.data(),fresh.piece.size()*sizeof(Seen::Piece),false))return false;
            Signature sum;
            if(!sign(row,fresh,sum)||sum!=row.seal)return false;
            if(!std::isfinite(row.size)||row.size<0||!std::isfinite(row.core)||row.core<0)return false;
            for(const auto& item:fresh.piece){
                if(!std::isfinite(item.area)||!(item.area>0))return false;
                for(int i=0;i<3;++i)
                    if(!std::isfinite(item.at[i])||!std::isfinite(item.out[i]))return false;
            }
            original=std::move(fresh);return true;
        }catch(...){return false;}
    }
    void write(Seen& town)const noexcept{
        if(fd<0||town.piece.empty()||town.piece.size()>4096)return;
        // Never eat into the place-store spill margin. One slot per town index.
        struct statvfs space{};
        if(::fstatvfs(fd,&space)!=0||space.f_frsize==0||
           space.f_bavail<(uint64_t(12288)<<20)/space.f_frsize)return;
        Record row;row.key=key;row.count=town.piece.size();row.size=town.size;row.core=town.core;
        if(!sign(row,town,row.seal))return;
        char tmp[80];std::snprintf(tmp,sizeof tmp,".%s.%ld",name,long(::getpid()));
        Descriptor f(::openat(fd,tmp,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600));
        if(f.fd<0)return;
        const bool ok=transfer(f.fd,&row,sizeof row,true)&&
            transfer(f.fd,town.piece.data(),town.piece.size()*sizeof(Seen::Piece),true);
        const int ended=::close(f.fd);f.fd=-1;
        if(!ok||ended!=0||::renameat(fd,tmp,fd,name)!=0)::unlinkat(fd,tmp,0);
    }
};
} // derived49

static void measurePlaces(){
    unsigned reused=0,calculated=0;
    const auto at=std::chrono::steady_clock::now();
    const All& s=all();auto& to=seenPlaces();to.assign(s.place.size(),{});constexpr int R=64,A=64,step=8;
    for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];if(!p.ready)continue;Seen& mine=to[i];
        const double r=std::sqrt(p.middle[0]*p.middle[0]+p.middle[1]*p.middle[1]+p.middle[2]*p.middle[2]),u[3]={p.middle[0]/r,p.middle[1]/r,p.middle[2]/r},high=std::max(1.2*p.half,2000.);
        double e[3]={std::abs(u[1])<.9?u[2]:0,std::abs(u[1])<.9?0:-u[2],std::abs(u[1])<.9?-u[0]:u[1]};const double l=std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);for(double& q:e)q/=l;const double n[3]={u[1]*e[2]-u[2]*e[1],u[2]*e[0]-u[0]*e[2],u[0]*e[1]-u[1]*e[0]};
        Camera c{};c.w=64;c.h=64;c.time=20297;c.tanHalf=.05f;c.nearBody=p.body;double eye[3];for(int k=0;k<3;++k){eye[k]=p.middle[k]+u[k]*high;c.nearEye[k]=eye[k]*1e-6;}
        c.forward={float(-u[0]),float(-u[1]),float(-u[2])};c.up={float(n[0]),float(n[1]),float(n[2])};c.right={float(e[0]),float(e[1]),float(e[2])};
        const float a[3]={float(u[0]*.7+e[0]*.714),float(u[1]*.7+e[1]*.714),float(u[2]*.7+e[2]*.714)},b[3]={float(u[0]*.7-e[0]*.714),float(u[1]*.7-e[1]*.714),float(u[2]*.7-e[2]*.714)};
        typedef std::shared_ptr<const void>(*Make)(const Camera&,const float*,const float*,float,float);auto own_=((Make)civCopies[p.copy].prepare)(c,a,b,.0046f,.0046f);if(!own_)continue;const View v{i,std::move(own_)};

        // Retain original prepare() and its once-only initialization. Only the
        // immutable footprint projection work is omitted on an exact cache hit.
        derived49::Cache table(i,p);
        if(table.read(mine)){++reused;continue;}
        ++calculated;
        const double grow=std::pow(500.,1./R),part=2*3.14159265358979*std::log(grow)/A;
        for(int k=0;k<R*A;k+=step){Rays ray{};Hits h;std::memset(&h,0,sizeof h);double d[most][3],far[most];
            for(int j=0;j<most;++j){const int m=k+std::min(j,step-1),ring=m/A;const double q=p.half*std::pow(grow,ring+1-R),w=2*3.14159265358979*(m%A+.618034*ring)/A;far[j]=q;double z=0;for(int x=0;x<3;++x){d[j][x]=-u[x]*high+q*(std::cos(w)*e[x]+std::sin(w)*n[x]);z+=d[j][x]*d[j][x];}
                z=std::sqrt(z);for(int x=0;x<3;++x){d[j][x]/=z;ray.d[x][j]=float(d[j][x]);}ray.far[j]=1e9f;ray.pixel[j]=.001f;}
            const unsigned bits=trace(v,ray,step,h);for(int j=0;j<step;++j)if(bits>>j&1){Seen::Piece q;double z=0,m=0;for(int x=0;x<3;++x){q.at[x]=eye[x]+d[j][x]*h.t[j];z+=q.at[x]*q.at[x];m+=(q.at[x]-p.middle[x])*(q.at[x]-p.middle[x]);}z=std::sqrt(z);for(int x=0;x<3;++x)q.out[x]=q.at[x]/z;q.area=far[j]*far[j]*part;mine.piece.push_back(q);mine.size=std::max(mine.size,std::sqrt(m));}}
        if(::getenv("PERI_CIV_CHECK"))std::fprintf(stderr,"PERI_CIV: place %s measured: %d of %d rays from above, %.0f m\n",p.name.c_str(),int(mine.piece.size()),R*A,mine.size);
        coreOf(p,mine);table.write(mine);if(::getenv("PERI_CIV_CHECK"))std::fprintf(stderr,"PERI_CIV: place %s core %.0f m\n",p.name.c_str(),mine.core);
    }
    std::fprintf(stderr,"PERI_CIV footprint reused=%u measured=%u seconds=%.3f\n",
       reused,calculated,std::chrono::duration<double>(std::chrono::steady_clock::now()-at).count());
}
// Before the places are measured (first prepare()) the hand-set half stands in.
static double pixelsOf(int i,const Camera& c){const Place& p=all().place[size_t(i)];double d=0;for(int k=0;k<3;++k){const double q=c.nearEye[k]*1e6-p.middle[k];d+=q*q;}const auto& s=seenPlaces();const double half=size_t(i)<s.size()&&s[size_t(i)].core>0?s[size_t(i)].core:p.half;return peri::screen::radius(c,half,std::max(1.,std::sqrt(d)-half));}
static float softly(double v,double a,double b){v=std::clamp(std::log(std::max(v,1e-9)/a)/std::log(b/a),0.,1.);return float(v*v*(3-2*v));}
// Metres from the camera to the ball round the lamps of a light file. Its points ask the walls for every lamp nearer than 400 m (seenShare), and a light file has none: within lampsNear of the ball the town shows its lamps itself.
constexpr double lampsNear=450;
static double toLamps(const Place& l,const Camera& c){double d=0;for(int k=0;k<3;++k){const double q=c.nearEye[k]*1e6-l.middle[k];d+=q*q;}return std::sqrt(d)-l.half;}
float ownLightShare(int place,const Camera& c){if(place<0||size_t(place)>=all().place.size()||all().place[size_t(place)].body!=c.nearBody)return 0;const float byPixel=softly(pixelsOf(place,c),140,280);const Place& p=all().place[size_t(place)];if(byPixel>=1||p.twin<0)return byPixel;
    const double x=std::clamp((toLamps(all().place[size_t(p.twin)],c)-lampsNear)/450,0.,1.);if(x>=1)return byPixel;const float far=float(x*x*(3-2*x));return x<=0?1.f:1-(1-byPixel)*far;}
bool several(){static const bool on=[]{const char* q=::getenv("PERI_CIV_SEVERAL");return q&&*q=='1';}();return on;}
static void measureOnce(){static std::once_flag once;std::call_once(once,measurePlaces);}      // one flag for everybody who asks
// Even an entire settlement can be smaller than a detector pixel. The
// clipped aperture in the renderer accounts for the projected area.
// Sparse downward observations can enlarge the declared region, never
// disqualify an unobserved spire, bridge or later addition to the town.
static double extentOf(const Place& p,const std::vector<Seen>& seen,size_t i){
    return i<seen.size()?std::max(p.half,seen[i].size):p.half;
}
static bool shows(const Camera& c,const Place& p,double half){
    const double* m=p.middle;double to[3],d=0,z=0,e=0,r=0,me=0;const double f[3]={c.forward.x,c.forward.y,c.forward.z};for(int k=0;k<3;++k){const double eye=c.nearEye[k]*1e6;to[k]=m[k]-eye;d+=to[k]*to[k];z+=to[k]*f[k];e+=eye*eye;r+=m[k]*m[k];me+=m[k]*eye;}
    d=std::sqrt(d);e=std::sqrt(e);r=std::sqrt(r);if(d<=half)return true;
    const double wide=double(c.tanHalf)*c.w/c.h,corner=std::atan(std::sqrt(wide*wide+double(c.tanHalf)*c.tanHalf));if(std::acos(std::clamp(z/d,-1.,1.))-std::asin(std::min(1.,half/d))>corner*1.02+2.*c.tanHalf/c.h)return false;
    const double ground=(r-half)*.99;if(!(ground>0)||e<=ground)return true;      // .99: valleys and the flat poles lie lower than the place
    return std::acos(std::clamp(me/(e*r),-1.,1.))-std::asin(std::min(1.,half/r))<std::acos(ground/e)+std::acos(std::min(1.,ground/(r+half)));
}
thread_local int onlyPlace=-1;
bool farTowns(){return true;}
static bool unseen(const Camera& c,int i){
    if(onlyPlace>=0)return i!=onlyPlace;
    const Place& p=all().place[size_t(i)];
    if(!elsewhere){      // PERI_CIV_OWNSEEN=1: on the camera's own world the same rule, but only beyond 50 of its own radii: nearer, its shadow and light may reach the picture while the place itself does not
        static const bool on=[]{const char* q=::getenv("PERI_CIV_OWNSEEN");return q&&*q=='1';}();if(!on||!allWorlds())return false;
        double d=0;for(int k=0;k<3;++k){const double q=p.middle[k]-c.nearEye[k]*1e6;d+=q*q;}return d>2500.*p.half*p.half&&!shows(c,p,p.half);
    }
    const auto& s=seenPlaces();const double half=extentOf(p,s,size_t(i));return !shows(c,p,half);
}
int seenTowns(const Camera& c,std::vector<FarTown>& to){
    const All& s=all();if(!s.listed||!s.done.load(std::memory_order_acquire))return -1;measureOnce();const auto& seen=seenPlaces();
    for(size_t i=0;i<s.place.size();++i){const Place& p=s.place[i];if(!p.ready||!p.light.empty()||p.body!=c.nearBody)continue;const double half=extentOf(p,seen,i);
        if(shows(c,p,half))to.push_back({int(i),{p.middle[0]-c.nearEye[0]*1e6,p.middle[1]-c.nearEye[1]*1e6,p.middle[2]-c.nearEye[2]*1e6},half});}
    return int(to.size());
}
int seenBalls(const Camera& c,std::vector<std::array<double,4>>& balls){
    const All& s=all();if(!s.listed||!s.done.load(std::memory_order_acquire))return -1;measureOnce();const auto& seen=seenPlaces();
    for(size_t i=0;i<s.place.size();++i){const Place& p=s.place[i];if(!p.ready||p.body!=c.nearBody)continue;const double half=extentOf(p,seen,i);if(shows(c,p,half))balls.push_back({p.middle[0]-c.nearEye[0]*1e6,p.middle[1]-c.nearEye[1]*1e6,p.middle[2]-c.nearEye[2]*1e6,std::max(half,p.half)});}
    return int(balls.size());
}
bool anySeen(const Camera& c){const All& s=all();if(s.listed&&!s.done.load(std::memory_order_acquire))return true;if(onlyPlace>=0)return true;measureOnce();const auto& seen=seenPlaces();for(size_t i=0;i<s.place.size();++i){const Place& p=s.place[i];if(p.ready&&p.body==c.nearBody&&shows(c,p,extentOf(p,seen,i)))return true;}return false;}
static std::vector<int> inPicture(const Camera& c,int but){             // places in the picture that may be large enough, the largest first; their balls are generous, each place decides itself in prepare()
    static const double least=[]{const char* q=::getenv("PERI_CIV_SMALL");return (q?std::atoi(q):12)*1e-3;}();const All& s=all();const double wide=double(c.tanHalf)*c.w/c.h,corner=std::atan(std::sqrt(wide*wide+double(c.tanHalf)*c.tanHalf));std::vector<std::pair<double,int>> in;
    for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];if(i==but||!p.ready||p.body!=c.nearBody||unseen(c,i))continue;const double x=p.middle[0]-c.nearEye[0]*1e6,y=p.middle[1]-c.nearEye[1]*1e6,z=p.middle[2]-c.nearEye[2]*1e6,l=std::sqrt(x*x+y*y+z*z);if(l<=p.half){in.push_back({-1e9,i});continue;}
        if(p.half<least*l*c.tanHalf)continue;if(std::acos(std::clamp((x*c.forward.x+y*c.forward.y+z*c.forward.z)/l,-1.,1.))-std::asin(p.half/l)<corner)in.push_back({-p.half/l,i});}
    std::sort(in.begin(),in.end());std::vector<int> to;for(const auto& q:in)to.push_back(q.second);return to;
}
static float shareNow(const Camera& c,int i){return byPixels()&&fades(c,all().place[size_t(i)])?ownLightShare(i,c):-1.f;}
std::vector<std::shared_ptr<const View>> others(const Camera& c,const float a[3],const float b[3],float ra,float rb,const View& but){
    std::vector<std::shared_ptr<const View>> to;All& s=all();if(!s.listed||!s.done.load(std::memory_order_acquire))return to;typedef std::shared_ptr<const void>(*Make)(const Camera&,const float*,const float*,float,float);
    for(int i:inPicture(c,but.place))if(auto v=((Make)civCopies[s.place[i].copy].prepare)(c,a,b,ra,rb))to.push_back(std::make_shared<const View>(View{i,std::move(v),1,fades(c,s.place[size_t(i)]),sight(c),shareNow(c,i)}));return to;
}
static int mainPlace(const Camera& c){
    measureOnce();const All& s=all();const auto& seen=seenPlaces();const double f[3]={c.forward.x,c.forward.y,c.forward.z},x[3]={c.right.x,c.right.y,c.right.z},y[3]={c.up.x,c.up.y,c.up.z},high=c.tanHalf,wide=high*c.w/c.h,corner=std::atan(std::sqrt(wide*wide+high*high));std::vector<int> in;
    for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];if(!p.ready||p.body!=c.nearBody||seen[i].piece.empty()||unseen(c,i))continue;double l=0,z=0;for(int k=0;k<3;++k){const double q=p.middle[k]-c.nearEye[k]*1e6;l+=q*q;z+=q*f[k];}l=std::sqrt(l);if(l<=seen[i].size+500)return -1;      // inside one: as before
        if(l<=p.half||std::acos(std::clamp(z/l,-1.,1.))-std::asin(p.half/l)<corner)in.push_back(i);}
    if(in.empty())return -1;if(in.size()==1)return in[0];
    const std::vector<double> key{c.nearEye[0],c.nearEye[1],c.nearEye[2],f[0],f[1],f[2],x[0],x[1],x[2],high,double(c.w),double(c.h),double(c.nearBody)};
    struct One {std::vector<double> key;int best;};static std::mutex door;static std::vector<One> held;std::lock_guard<std::mutex> hold(door);for(const auto& q:held)if(q.key==key)return q.best;
    int best=-1;double most_=0;const auto soft=[](double v){v=std::clamp(v,0.,1.);return v*v*(3-2*v);};
    for(int i:in){double sum=0;for(const auto& q:seen[i].piece){double d[3],l=0,z=0,a=0,b=0,o=0;for(int k=0;k<3;++k){d[k]=q.at[k]-c.nearEye[k]*1e6;l+=d[k]*d[k];z+=d[k]*f[k];a+=d[k]*x[k];b+=d[k]*y[k];o-=d[k]*q.out[k];}if(z<=0)continue;l=std::sqrt(l);o/=l;
            sum+=q.area/(z*z)*std::max(o,.25)*soft((o+.02)/.07)*soft((1.05-std::abs(a)/z/wide)*10)*soft((1.05-std::abs(b)/z/high)*10);}      // .25: walls seen from the side; below the horizon: nothing
        sum/=4*wide*high;if(::getenv("PERI_CIV_CHECK"))std::fprintf(stderr,"PERI_CIV: place %s fills %.4f thousandths of this picture\n",s.place[i].name.c_str(),sum*1000);if(sum>most_){most_=sum;best=i;}}
    if(held.size()>=16)held.erase(held.begin());held.push_back({key,best});return best;
}
std::shared_ptr<const View> prepare(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    All& s=all();if(s.listed&&!s.done.load(std::memory_order_acquire)){const char* q=::getenv("PERI_CIV_PREPARE");if(!q||*q!='1')return {};static std::once_flag once;std::call_once(once,[]{prepareAll();});}
    typedef std::shared_ptr<const void>(*Make)(const Camera&,const float*,const float*,float,float);
    const auto ask=[&](int i)->std::shared_ptr<const View>{auto v=((Make)civCopies[s.place[i].copy].prepare)(c,a,b,ra,rb);return v?std::make_shared<const View>(View{i,std::move(v),1,fades(c,s.place[size_t(i)]),sight(c),shareNow(c,i)}):nullptr;};
    if(!s.listed)return s.place[0].body==c.nearBody?ask(0):nullptr;
    static const bool most_=[]{const char* q=::getenv("PERI_CIV_MAINPLACE");return several()||(q&&*q=='1');}();if(most_)if(const int i=mainPlace(c);i>=0)if(auto v=ask(i))return v;
    int best[4],n=0;double far[4];                              // the four nearest on this body, nearest first
    for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];if(!p.ready||p.body!=c.nearBody||unseen(c,i))continue;double d=0;for(int k=0;k<3;++k){const double q=c.nearEye[k]*1e6-p.middle[k];d+=q*q;}d=std::max(0.,std::sqrt(d)-p.half);
        if(n==4&&far[3]<=d)continue;int at=n<4?n++:3;while(at>0&&far[at-1]>d){far[at]=far[at-1];best[at]=best[at-1];--at;}far[at]=d;best[at]=i;}
    for(int i=0;i<n;++i)if(auto v=ask(best[i]))return v;
    if(several())for(int i:inPicture(c,-1))if(auto v=ask(i))return v;      // more than four places nearer, none of them drawn
    return {};
}
static unsigned traceAll(const View& v,const Rays& r,int lanes,Hits& h);
bool handsOver(const View& v){return v.far;}
float shareOf(const View& v){return v.share;}
static unsigned exposed(const View& v,int lanes,Hits& h,unsigned bits){
    if(!bits||!(v.far||darkness()))return bits;
    for(int i=0;i<lanes;++i)if(bits>>i&1){float k=darkness()&1?0:v.share>=0?v.share:v.far?nearShare(h.t[i]*v.zoom):1;if(k!=1)for(int c=0;c<3;++c)h.glow[c][i]*=k;}
    return bits;
}
unsigned trace(const View& v,const Rays& r,int lanes,Hits& h){
    return exposed(v,lanes,h,traceAll(v,r,lanes,h));
}
static unsigned traceAll(const View& v,const Rays& r,int lanes,Hits& h){
    const CivCopy& c=of(v);if(c.version==11)return ((unsigned(*)(const void*,const Rays&,int,Hits&))c.trace)(in(v),r,lanes,h);
    if(r.moved)return 0;
    if(c.version==10){civold10::Hits old;std::memset(&old,0,sizeof old);const unsigned bits=((unsigned(*)(const void*,const Rays&,int,civold10::Hits&))c.trace)(in(v),r,lanes,old);if(bits){takeOld(old,h);std::memcpy(h.bare,old.bare,sizeof h.bare);}return bits;}
    civold::Hits old;std::memset(&old,0,sizeof old);const unsigned bits=((unsigned(*)(const void*,const Rays&,int,civold::Hits&))c.trace)(in(v),r,lanes,old);if(bits){takeOld(old,h);if(c.shares)((bool(*)(const void*,float(*)[most],float(*)[most]))c.shares)(in(v),&h.skySeen,h.aroundLand);}return bits;
}
static_assert(sizeof(Veil)==sizeof(civold::Veil)&&sizeof(Probe)==sizeof(civold::Probe)&&sizeof(LampSpot)==sizeof(civold::LampSpot)&&sizeof(Chart)==sizeof(civold::Chart)&&veilsMost==civold::veilsMost&&most==civold::most&&offsetof(Rays,pixel)==offsetof(civold::Rays,pixel));
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]){return ((int(*)(const void*,const Rays&,int,Veil*))of(v).veils)(in(v),r,lanes,out);}
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){((void(*)(const void*,const Rays&,int,unsigned,float*,float*))of(v).shadow)(in(v),r,lanes,which,a,b);}
bool hasLampsAt(const View& v){const CivCopy& c=of(v);return c.lampsAt&&c.hasLampsAt&&((bool(*)(const void*))c.hasLampsAt)(in(v));}
void lampsAt(const View& v,int count,const float x[3][most],const float n[3][most],const float px[most],float rgb[3][most]){
    if(const auto f=of(v).lampsAt)((void(*)(const void*,int,const float(*)[most],const float(*)[most],const float*,float(*)[most]))f)(in(v),count,x,n,px,rgb);
    else for(int k=0;k<3;++k)for(int i=0;i<count;++i)rgb[k][i]=0;}
int lamps(const View& v,const LampSpot*& first){if(darkness()&3){first=nullptr;return 0;}return ((int(*)(const void*,const LampSpot*&))of(v).lamps)(in(v),first);}
void lampsIn(const View& v,const double lo[3],const double hi[3],bool day,std::vector<LampSpot>& out){if(const auto f=of(v).lampsIn)((void(*)(const void*,const double*,const double*,bool,std::vector<LampSpot>&))f)(in(v),lo,hi,day,out);}
float openTo(const View& v,const double a[3],const double b[3]){const auto f=of(v).openTo;return f?((float(*)(const void*,const double*,const double*))f)(in(v),a,b):1.f;}
Chart chart(const View& v){return ((Chart(*)(const void*))of(v).chart)(in(v));}
unsigned blocked(const View& v,const Probe& p,int n){return ((unsigned(*)(const void*,const Probe&,int))of(v).blocked)(in(v),p,n);}
void shaded(const View& v,const Probe& p,float r,int n,float out[]){((void(*)(const void*,const Probe&,float,int,float*))of(v).shaded)(in(v),p,r,n,out);}
void lampShade(const View& v,const Probe& p,float r,int n,const float live[],int lamp,float out[]){
    const CivCopy& c=of(v);
    if(!c.lampShade)return shaded(v,p,r,n,out);
    using Shade=void(*)(const void*,const Probe&,float,int,const float*,int,float*);
    ::civ::penumbra::resolve<most>(p,r,n,live,lamp,out,[&](const Probe& q,const float* use,float* to){
        reinterpret_cast<Shade>(c.lampShade)(in(v),q,r,n,use,lamp,to);
    });
}
bool air(const View& v,const Rays& r,int lanes,float add[3][most]){return ((bool(*)(const void*,const Rays&,int,float(*)[most]))of(v).air)(in(v),r,lanes,add);}
// Lamps smaller than a pixel (PERI_CIV_POINTS). Places without the function show their lamps as before.
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]){const CivCopy& c=of(v);return c.points&&((bool(*)(const void*,const Rays&,int,unsigned,const float*,bool,float(*)[most],float*))c.points)(in(v),r,lanes,bits,back,late,add,metres);}
// Could this town of light be in the picture: inside its corners, and not behind the planet?
static bool inSight(const Camera& c,const Place& p,bool alone){      // alone: nothing else shows this town, so it never gives way
    const double e[3]={c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},x=p.middle[0]-e[0],y=p.middle[1]-e[1],z=p.middle[2]-e[2],l=std::sqrt(x*x+y*y+z*z);if((!alone&&(l+p.half)*sight(c)<25000)||(!lightsAlone&&l<p.from))return false;if(l<=p.half)return true;
    const double D=std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]),T=std::sqrt(p.middle[0]*p.middle[0]+p.middle[1]*p.middle[1]+p.middle[2]*p.middle[2]),low=std::min(D,T)-5000;
    if(std::acos(std::clamp((e[0]*p.middle[0]+e[1]*p.middle[1]+e[2]*p.middle[2])/(D*T),-1.,1.))-p.half/T>std::acos(std::clamp(low/D,-1.,1.))+std::acos(std::clamp(low/T,-1.,1.)))return false;
    const double wide=double(c.tanHalf)*c.w/c.h,corner=std::atan(std::sqrt(wide*wide+double(c.tanHalf)*c.tanHalf));return std::acos(std::clamp((x*c.forward.x+y*c.forward.y+z*c.forward.z)/l,-1.,1.))-std::asin(p.half/l)<corner+.01;
}
void coneOf(const Camera& c,const View& v,float (&q)[4]){
    const Place& p=all().place[v.place];q[0]=q[1]=q[2]=0;q[3]=-2;if(p.light.empty())return;const double x=p.middle[0]-c.nearEye[0]*1e6,y=p.middle[1]-c.nearEye[1]*1e6,z=p.middle[2]-c.nearEye[2]*1e6,l=std::sqrt(x*x+y*y+z*z);if(l<=p.half*1.01)return;
    q[0]=float(x/l);q[1]=float(y/l);q[2]=float(z/l);q[3]=float(std::cos(std::min(3.1,std::asin(p.half/l)+.005+20*c.tanHalf/c.h)));if(q[3]>.99999f)q[3]=.99999f;      // the points reach a few pixels past the town; the cap: single numbers end there
}
float riseOf(const View& v){return v.rise;}
std::vector<std::shared_ptr<const View>> lightsFrom(const Camera& c,const float a[3],const float b[3],float ra,float rb){lightsAlone=true;auto to=faraway(c,a,b,ra,rb,nullptr);lightsAlone=false;return to;}
float metresTo(const Camera& c,const View& v){const Place& p=all().place[v.place];double d=0;for(int k=0;k<3;++k){const double e=c.nearEye[k]*1e6-p.middle[k];d+=e*e;}return float(std::sqrt(d));}
bool lightsAt(int body){for(const Place& p:all().place)if(p.lit&&p.body==body)return true;return false;}
bool anyLights(){static const bool on=[]{for(const Place& p:all().place)if(p.lit)return true;return false;}();return on;}
// How far the lamps of a town have come up under these suns: the mean over all ranks, as pts::upAll.
static float riseAt(const Place& p,const float a[3],const float b[3]){
    const double r=std::sqrt(p.middle[0]*p.middle[0]+p.middle[1]*p.middle[1]+p.middle[2]*p.middle[2]);double x=0,y=0;for(int k=0;k<3;++k)x+=a[k]*p.middle[k]/r,y+=b[k]*p.middle[k]/r;
    dusk::Share got;const char* q=look(p,"PERI_CIV_CLOUDLAMPS");if(q&&*q=='1'&&peri_civ_open){double to[2];peri_civ_open(p.middle,to);got={to[0],to[1]};}if(!dusk::wanted())return dusk::dark(x,y,got);const auto now=dusk::now(x,y,got);double sum=0;for(int i=0;i<32;++i)sum+=dusk::rise((i+.5)/32,now);return float(sum/32);
}
std::vector<std::shared_ptr<const View>> faraway(const Camera& q,const float a[3],const float b[3],float ra,float rb,const View* but){
    std::vector<std::shared_ptr<const View>> to;All& s=all();if(elsewhere||(s.listed&&!s.done.load(std::memory_order_acquire)))return to;typedef std::shared_ptr<const void>(*Make)(const Camera&,const float*,const float*,float,float);
    for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];const CivCopy& c=civCopies[p.copy];
        if(!p.light.empty()){typedef std::shared_ptr<const void>(*Light)(const char*,const Camera&,const float*,const float*,float,float);if(p.mirrorsModel||!p.lit||p.body!=q.nearBody||(!lightsAlone&&toLamps(p,q)<=lampsNear))continue;bool alone=true;float rest_=1,with_=0;if(!lightsAlone)for(int k:drawnNow)if(s.place[size_t(k)].twin==i){if(byPixels()){with_=ownLightShare(k,q);rest_=1-with_;}else alone=false;}
            const float rise=riseAt(p,a,b);if(with_>0&&rise>0&&inSight(q,p,false))if(auto v=((Light)c.lightOnly)(p.light.c_str(),q,a,b,ra,rb))to.push_back(std::make_shared<const View>(View{i,std::move(v),rise*with_}));
            if(!(rest_>0)||!inSight(q,p,alone))continue;const float up=rise*rest_;if(up>0)if(auto v=((Light)c.lightOnly)(p.light.c_str(),q,a,b,alone?-ra:ra,rb))to.push_back(std::make_shared<const View>(View{i,std::move(v),up}));continue;}
        if(lightsAlone)continue;
        if((s.listed&&!p.ready)||p.body!=q.nearBody||!c.points||!c.distant||(but&&but->place==i))continue;if(auto v=((Make)c.distant)(q,a,b,ra,rb))to.push_back(std::make_shared<const View>(View{i,std::move(v)}));}
    return to;
}
// Plants: only the first place on Pelagos has climbers of its own.
static int garden(){const All& s=all();for(int i=0;i<int(s.place.size());++i)if(s.place[i].body==0&&(!s.listed||s.place[i].ready))return i;return -1;}
// The place round this point; without one the first, as before.
static int gardenAt(const double a[3]){static const bool on=[]{const char* q=::getenv("PERI_CIV_TOWNPLANTS");return q&&*q=='1';}();const All& s=all();if(on&&s.listed)for(int i=0;i<int(s.place.size());++i){const Place& p=s.place[i];if(p.body!=0||!p.ready)continue;double d=0;for(int k=0;k<3;++k){const double q=a[k]-p.middle[k];d+=q*q;}if(d<(p.half+60)*(p.half+60))return i;}return garden();}
bool touch(const double a[3],const double d[3],double far,double& t,double n[3],bool& holds){const int i=gardenAt(a);return i>=0&&((bool(*)(const double*,const double*,double,double&,double*,bool&))civCopies[all().place[i].copy].touch)(a,d,far,t,n,holds);}
static bool middleOf(int i,double (&o)[3]){const All& s=all();if(!s.listed)return ((bool(*)(double(&)[3]))civCopies[0].middle)(o);for(int k=0;k<3;++k)o[k]=s.place[size_t(i)].middle[k];return true;}
bool middle(double (&o)[3]){const int i=garden();return i>=0&&middleOf(i,o);}
bool taken(const double w[3],double r){                         // any ready place; far ones answer without being asked
    All& s=all();for(const Place& p:s.place){if(!p.ready||p.body!=0||!civCopies[p.copy].taken)continue;double d=0;for(int k=0;k<3;++k){const double q=w[k]-p.middle[k];d+=q*q;}
        if(d<(p.half+60)*(p.half+60)&&((bool(*)(const double*,double))civCopies[p.copy].taken)(w,r))return true;}return false;}
}
int bodyOf(const View& v){return all().place[v.place].body;}
int numberOf(const View& v){return v.place;}
bool middle(const View& v,double (&o)[3]){return all().place[size_t(v.place)].light.empty()&&middleOf(v.place,o);}
bool stands(const View& v,const double a[3],const double d[3],double far,double* at){double t=far,n[3];bool holds;const auto ask=(bool(*)(const double*,const double*,double,double&,double*,bool&))civCopies[all().place[size_t(v.place)].copy].touch;if(!ask||!ask(a,d,far,t,n,holds))return false;if(at)*at=t;return true;}
bool sourceOnly(const View& v){
    const auto& c=of(v);
    return (c.version==11||c.version==9)&&c.traceEmission&&
           all().place[size_t(v.place)].light.empty();
}
unsigned traceEmission(const View& v,const Rays& r,int lanes,Hits& h){
    const auto& c=of(v);
    if(!sourceOnly(v))return trace(v,r,lanes,h);
    if(c.version==9){
        // The narrow old ABI has no translated ray origin. Match traceAll.
        if(r.moved)return 0;
        civold::Hits old{};
        const auto bits=((unsigned(*)(const void*,const Rays&,int,civold::Hits&))c.traceEmission)(in(v),r,lanes,old);
        if(bits){
            static_assert(sizeof h.glow==sizeof old.glow&&sizeof h.t==sizeof old.t);
            std::memcpy(h.t,old.t,sizeof h.t);
            std::memcpy(h.glow,old.glow,sizeof h.glow);
        }
        return exposed(v,lanes,h,bits);
    }
    const auto bits=((unsigned(*)(const void*,const Rays&,int,Hits&))c.traceEmission)(in(v),r,lanes,h);
    return exposed(v,lanes,h,bits);
}
int emitterBounds(const View& v,void* context,EmitterVisit visit){
    if((darkness()&1)||!all().place[size_t(v.place)].light.empty())return 0;
    if(const auto f=of(v).emitterBounds)
        // A reference to the callback is an ordinary object reference,
        // including through the erased interface used by language ports.
        return ((int(*)(const void*,void*,const EmitterVisit&))f)(in(v),context,visit);
    return 0;
}
bool searches(const View& v){return of(v).lampsIn!=nullptr;}
bool opens(const View& v){return of(v).openTo!=nullptr;}
std::shared_ptr<void>& keptFor(const View& v,int which){return all().place[size_t(v.place)].kept[which&1];}
const char* nameOf(const View& v){return all().place[v.place].name.c_str();}
const char* placeName(int i){return i<0||size_t(i)>=all().place.size()?"":all().place[size_t(i)].name.c_str();}
float ownRise(int i,const Camera& c,const float a[3],const float b[3]){if(i<0||size_t(i)>=all().place.size())return 0;const Place& p=all().place[size_t(i)];return riseAt(p,a,b)*(byPixels()?ownLightShare(i,c):1.f);}
const char* setting(const View& v,const char* n){return look(all().place[v.place],n);}
bool placeAt(int index,int& body,double (&m)[3],double& half){for(const Place& p:all().place)if(p.ready&&index--==0){body=p.body;half=p.half;for(int k=0;k<3;++k)m[k]=p.middle[k];return true;}return false;}
bool planted(const char*& place,const char*& beds){const int i=garden();if(i<0)return false;const Place& p=all().place[i];place=look(p,"PERI_CIV_PLACE");beds=look(p,"PERI_CIV_BEDS");return true;}
static const Place* further(int k){const int first=garden();if(!all().listed)return nullptr;for(int i=0;i<int(all().place.size());++i){const Place& p=all().place[i];if(i==first||p.body!=0||!p.ready)continue;if(--k==0)return &p;}return nullptr;}
const char* plantedNext(int k){const Place* p=further(k);if(!p)return nullptr;const char* q=look(*p,"PERI_CIV_PLACE");return q?q:"";}
const char* plantedBeds(int k){static const bool on=[]{const char* q=::getenv("PERI_CIV_TOWNPLANTS");return q&&*q=='1';}();const Place* p=on?further(k):nullptr;return p?look(*p,"PERI_CIV_BEDS"):nullptr;}
bool ready(){const All& s=all();return !s.listed||s.done.load(std::memory_order_acquire);}
const char* report(){return all().said.c_str();}
bool prepareAll(){
    static std::mutex one;std::lock_guard<std::mutex> hold(one);All& s=all();if(!s.listed)return true;if(s.done.load(std::memory_order_acquire))return s.good;
    bool good=!s.bad;
    s.said+="common settings, they win over every place:";for(const char* q:common)if(const char* e=(::getenv)(q))s.said+=std::string(" ")+q+"="+e;s.said+="\n";
    std::vector<std::string> lines(s.place.size());std::vector<char> fine(s.place.size(),0);std::atomic<int> next{0};
    std::vector<int> order;std::vector<char> taken_(s.place.size(),0);      // PERI_CIV_PREPAREFIRST: who loads first; the long ones last would leave seven processors waiting
    if(const char* q=(::getenv)("PERI_CIV_PREPAREFIRST")){
        const auto enqueue=[&](const std::string& l){
            for(size_t a=0;a<=l.size();){
                size_t b=l.find(',',a);if(b==std::string::npos)b=l.size();
                const auto name=l.substr(a,b-a);
                for(int i=0;i<int(s.place.size());++i)if(!taken_[i]&&s.place[i].light.empty()&&s.place[i].name==name){
                    taken_[i]=1;order.push_back(i);
                }
                a=b+1;
            }
        };
        // Migrate only the original 29-place preset on its 36-place successor.
        // Leave place IDs, light twins, reports and any other explicit priority untouched.
        if(!s.bad && !std::strcmp(q,
            "skylight-city,moon-capital,gorge,monostreet,pass-town,ocean-capital,raft-city,"
            "work-aqueduct,work-bridge,work-dam,work-stair,town-15575,garden-town,hanging-city,"
            "shipstreet,hanging-mast,town-la1,cloud-ring,ark,town-15466,hamlet,sulphur,ice-city,"
            "rim-city,pilgrim-ship,lava-bridge,sledge-town,harbour-ship,freight-giant") &&
           std::count_if(s.place.begin(),s.place.end(),[](const Place& p){return p.light.empty();})==36){
            enqueue(
                "town-16158,carved-town,moon-capital,monostreet,ocean-capital,gorge,raft-city,"
                "work-aqueduct,skylight-city,work-bridge,town-15575,pass-town,hanging-city,work-dam,"
                "work-stair,walk-town,garden-town,hanging-mast,town-la1,harbour-tropic,cloud-ring,rim-city,"
                "town-15466,shipstreet,hamlet,ark,ice-city,sulphur,breakers-wreck,pilgrim-ship,bowcity,"
                "sledge-town,lava-bridge,freight-giant,gorge-carrier,harbour-ship");
            if(order.size()!=36){order.clear();std::fill(taken_.begin(),taken_.end(),0);}
        }
        if(order.empty())enqueue(q);
    }
    for(int i=0;i<int(s.place.size());++i)if(!taken_[i])order.push_back(i);
    const auto work=[&]{for(int j;(j=next.fetch_add(1))<int(order.size());){const int i=order[j];Place& p=s.place[i];if(!p.light.empty()){p.lit=((bool(*)(const char*,double(&)[3],double&))civCopies[p.copy].lightSize)(p.light.c_str(),p.middle,p.half);lines[i]=p.name+(p.lit?": light from afar ready\n":": no light from afar\n");fine[i]=1;continue;}const auto t=std::chrono::steady_clock::now();const size_t m=memory();const bool ok=build(p,i);char line[256];
        std::snprintf(line,sizeof line,"%s: %s, body %d, %.1f s, %+.0f MB (program %zu MB)\n",p.name.c_str(),ok?"ready":"FAILED",p.body,std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count(),double(memory())-double(m),memory());lines[i]=line;std::fprintf(stderr,"PERI_CIV place %s",line);p.ready=ok;fine[i]=ok;}};
    int wide=1;if(const char* q=(::getenv)("PERI_CIV_PREPAREWIDE"))wide=std::max(1,std::min(8,std::atoi(q)));std::vector<std::thread> crew;for(int k=1;k<wide&&k<int(s.place.size());++k)crew.emplace_back(work);work();for(auto& q:crew)q.join();
    for(size_t i=0;i<lines.size();++i){s.said+=lines[i];good=good&&fine[i];}
    s.good=good;s.done.store(true,std::memory_order_release);return good;
}
}
extern "C" char* civPlaceEnv(int copy,const char* n){using namespace civcity;All& s=all();const int i=s.ofCopy[copy];if(i<0&&!std::strcmp(civCopies[copy].name,"lights"))return !std::strcmp(n,"PERI_CIV_POINTS")?const_cast<char*>("1"):(::getenv)(n);return i<0?nullptr:const_cast<char*>(look(s.place[i],n));}
extern "C" [[noreturn]] void civPlaceExit(int copy,int code){
    if(civcity::back)std::longjmp(*civcity::back,1);std::fprintf(stderr,"PERI_CIV: place %s ends the program, code %d\n",civCopies[copy].name,code);::exit(code);}
