#pragma once
// Baked heads from files. A baked head depends on nothing but the control net of its face and on the code that bakes it, so one file serves every place, every release and every process.
//   PERI_CIV_HEADSTORE=FOLDER        a head whose file is there is mapped into memory (all places and programs share the same pages) instead of baked; one that has none is baked as always and its file written.
//   PERI_CIV_HEADSTORE_MB=1000       most the folder may hold; files unused for the longest time go first. 10 GB of the disk always stay free.
//   PERI_CIV_HEADSTORE_CHECK=1       test: bake every head all the same and compare it with its file.   PERI_CIV_HEADSTORE_SAY=1: a line for every head.
// Not set: nothing here is done. Missing, cut, damaged or of another code: baked as always.
// The name holds the checksum of the net and of the baking code (HEAD_CODE, set by put-heads.py). A file is written under another name and then renamed: nobody sees half a file.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>
namespace civ::headstore {
// The numbers of one grid: own memory, or a part of a mapped file. Reads always go through p.
struct Grid {
    std::vector<std::int16_t> own;const std::int16_t* p=nullptr;size_t n=0;
    Grid()=default;Grid(const Grid&)=delete;Grid& operator=(const Grid&)=delete;
    void assign(size_t k,std::int16_t v){own.assign(k,v);p=own.data();n=k;}
    void look(const std::int16_t* q,size_t k){own=std::vector<std::int16_t>();p=q;n=k;}
    const std::int16_t* data()const{return p;}size_t size()const{return n;}std::int16_t& operator[](size_t i){return own[i];}
};
struct Map {void* at=nullptr;size_t n=0;Map()=default;Map(const Map&)=delete;Map& operator=(const Map&)=delete;~Map(){drop();}void drop(){if(at)::munmap(at,n);at=nullptr;n=0;}};
struct Box {float o[3],h;std::int32_t nx,ny,nz,zero;std::uint64_t n;};static_assert(sizeof(Box)==40);
struct Top {char word[8];std::uint64_t code,net,net2;Box box[2];std::uint64_t sum,zero;};static_assert(sizeof(Top)==128);
inline std::uint64_t step(std::uint64_t a,std::uint64_t v){a=(a^v)*0x9e3779b97f4a7c15ull;return a^(a>>32);}
inline std::uint64_t sum(const void* at,size_t n,std::uint64_t from){const char* p=static_cast<const char*>(at);std::uint64_t h[4]={from,from+1,from+2,from+3};size_t i=0;for(;i+32<=n;i+=32)for(int k=0;k<4;++k){std::uint64_t v;std::memcpy(&v,p+i+8*size_t(k),8);h[k]=step(h[k],v);}
    if(i<n){char last[32]={};std::memcpy(last,p+i,n-i);for(int k=0;k<4;++k){std::uint64_t v;std::memcpy(&v,last+8*size_t(k),8);h[k]=step(h[k],v);}}std::uint64_t a=n;for(auto q:h)a=step(a,q);return a;}
inline const char* folder(){static const char* const f=[]()->const char*{const char* q=std::getenv("PERI_CIV_HEADSTORE");return q&&*q&&!(*q=='0'&&!q[1])?q:nullptr;}();return f;}
inline bool wants(const char* n){const char* q=std::getenv(n);return q&&*q=='1';}
inline bool checks(){static const bool b=wants("PERI_CIV_HEADSTORE_CHECK");return b;}
inline bool says(){static const bool b=wants("PERI_CIV_HEADSTORE_SAY");return b;}
struct Key {std::uint64_t code=0,net=0,net2=0;std::string name()const{char t[64];std::snprintf(t,sizeof t,"/%016llx-%016llx.head",(unsigned long long)code,(unsigned long long)net);return folder()+std::string(t);}};
inline Key key(std::uint64_t code,const void* net,size_t n){Key k;k.code=code;if(folder()){k.net=sum(net,n,11);k.net2=sum(net,n,1000003);}return k;}
inline size_t pad(size_t n){return (n+63)/64*64;}
inline std::uint64_t whole(Top t,const char* body,size_t n){t.sum=0;return sum(body,n,sum(&t,sizeof t,5));}
// C: Cells with o,h,nx,ny,nz,d. True: both are complete and look into the mapped file.
template<class C> bool read(const Key& k,C& a,C& b,Map& m){
    if(!folder())return false;const std::string name=k.name();const int f=::open(name.c_str(),O_RDONLY|O_CLOEXEC);if(f<0)return false;
    const auto no=[&](const char* why){std::fprintf(stderr,"HEADSTORE: %s %s, baked instead\n",name.c_str(),why);m.drop();return false;};
    struct stat s;const bool good=::fstat(f,&s)==0&&s.st_size>off_t(sizeof(Top));if(good){void* p=::mmap(nullptr,size_t(s.st_size),PROT_READ,MAP_SHARED|MAP_POPULATE,f,0);if(p!=MAP_FAILED){m.at=p;m.n=size_t(s.st_size);}}if(good)::futimens(f,nullptr);::close(f);
    if(!m.at)return no("cannot be mapped");const char* q=static_cast<const char*>(m.at);Top t;std::memcpy(&t,q,sizeof t);
    if(std::memcmp(t.word,"PERIHEAD",8)||t.code!=k.code||t.net!=k.net||t.net2!=k.net2)return no("belongs to another head");
    for(const Box& x:t.box)if(x.nx<2||x.ny<2||x.nz<2||x.nx>4096||x.ny>4096||x.nz>4096||x.n!=std::uint64_t(x.nx)*std::uint64_t(x.ny)*std::uint64_t(x.nz)+2)return no("is damaged");
    const size_t one=pad(t.box[0].n*2),two=pad(t.box[1].n*2);if(m.n!=sizeof t+one+two)return no("has another size");if(whole(t,q+sizeof t,one+two)!=t.sum)return no("is damaged");
    C* to[2]={&a,&b};const char* at=q+sizeof t;for(int i=0;i<2;++i){const Box& x=t.box[i];std::memcpy(&to[i]->o,x.o,12);to[i]->h=x.h;to[i]->nx=x.nx;to[i]->ny=x.ny;to[i]->nz=x.nz;to[i]->d.look(reinterpret_cast<const std::int16_t*>(at),x.n);at+=i?0:one;}
    if(says())std::fprintf(stderr,"HEADSTORE: read %016llx\n",(unsigned long long)k.net);return true;
}
inline bool folders(const std::string& path){for(size_t i=1;i<=path.size();++i)if(i==path.size()||path[i]=='/')if(::mkdir(path.substr(0,i).c_str(),0755)!=0&&errno!=EEXIST)return false;return true;}
// Room for `more` bytes. Touches only plain files called *.head, and *.head.*part older than an hour, in this folder.
inline bool room(std::uint64_t more){
    static const std::uint64_t most=[]{const char* q=std::getenv("PERI_CIV_HEADSTORE_MB");const double v=q?std::atof(q):0;return std::uint64_t((v>0?v:1000)*1e6);}();
    struct Old {time_t at;std::uint64_t size;std::string name;};std::vector<Old> all;std::uint64_t held=0;DIR* d=::opendir(folder());if(!d)return false;const time_t now=::time(nullptr);
    while(const dirent* e=::readdir(d)){const std::string n=e->d_name,p=folder()+("/"+n);const size_t w=n.find(".head");struct stat s;if(w==std::string::npos||::lstat(p.c_str(),&s)!=0||!S_ISREG(s.st_mode))continue;if(w+5==n.size()){held+=std::uint64_t(s.st_size);all.push_back({s.st_mtime,std::uint64_t(s.st_size),p});}else if(n.size()>5&&n.compare(n.size()-5,5,".part")==0&&now-s.st_mtime>3600)::unlink(p.c_str());}
    ::closedir(d);if(held+more>most){std::sort(all.begin(),all.end(),[](const Old& x,const Old& y){return x.at<y.at;});for(const auto& q:all){if(held+more<=most)break;if(now-q.at>3600&&::unlink(q.name.c_str())==0)held-=q.size;}}      // what this start uses is younger than an hour and stays
    struct statvfs v;return held+more<=most&&::statvfs(folder(),&v)==0&&std::uint64_t(v.f_bavail)*v.f_frsize>more+(std::uint64_t(10)<<30);}
template<class C> void write(const Key& k,const C& a,const C& b){
    if(!folder())return;static const bool there=folders(folder());const std::string name=k.name();const C* from[2]={&a,&b};Top t;std::memset(&t,0,sizeof t);std::memcpy(t.word,"PERIHEAD",8);t.code=k.code;t.net=k.net;t.net2=k.net2;
    for(int i=0;i<2;++i){Box& x=t.box[i];static_assert(sizeof from[i]->o==12);std::memcpy(x.o,&from[i]->o,12);x.h=from[i]->h;x.nx=from[i]->nx;x.ny=from[i]->ny;x.nz=from[i]->nz;x.n=from[i]->d.size();}
    const size_t one=pad(t.box[0].n*2),two=pad(t.box[1].n*2);std::vector<char> body(one+two,0);std::memcpy(body.data(),a.d.data(),t.box[0].n*2);std::memcpy(body.data()+one,b.d.data(),t.box[1].n*2);t.sum=whole(t,body.data(),body.size());
    static std::atomic<bool> told{false};static std::atomic<unsigned> count{0};bool ok=there&&room(sizeof t+body.size());const std::string part=name+"."+std::to_string(::getpid())+"-"+std::to_string(reinterpret_cast<std::uintptr_t>(&count))+"-"+std::to_string(++count)+".part";
    if(ok){std::FILE* f=std::fopen(part.c_str(),"wb");ok=f&&std::fwrite(&t,sizeof t,1,f)==1&&std::fwrite(body.data(),1,body.size(),f)==body.size();if(f)ok=std::fclose(f)==0&&ok;if(ok)ok=std::rename(part.c_str(),name.c_str())==0;if(!ok&&f)::unlink(part.c_str());}
    if(says()&&ok)std::fprintf(stderr,"HEADSTORE: written %016llx\n",(unsigned long long)k.net);if(!ok&&!told.exchange(true))std::fprintf(stderr,"HEADSTORE: NOT WRITTEN, no room or no folder %s\n",folder());
}
template<class C> bool same(const C& a,const C& b){return std::memcmp(&a.o,&b.o,sizeof a.o)==0&&a.h==b.h&&a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz&&a.d.size()==b.d.size()&&std::memcmp(a.d.data(),b.d.data(),a.d.size()*2)==0;}
}
