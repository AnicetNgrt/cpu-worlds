#pragma once
// The great wheel's stored pictures from a file: what the tiles, the land, the bulkheads and the side walls look like from afar, and which patches of the ring see each other.
// They follow from the source and the settings of the wheel alone. PERI_CIV_WHEELSTORE=FOLDER: read them if their file is there, otherwise calculate them as always and write the file. Not set: nothing here is done.
// The name holds the checksum of the source (civ-cable-key.hpp, by put-wheelstore.py) and of every setting the source names (of a path only the last name: the folder changes with every release). Missing, cut or damaged: calculated as always, and written again.
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>
#include "civ-cable-key.hpp"
namespace wheelstore {
inline const char* folder(){const char* q=std::getenv("PERI_CIV_WHEELSTORE");return q&&*q&&!(*q=='0'&&!q[1])?q:nullptr;}
inline std::uint64_t step(std::uint64_t a,std::uint64_t v){a=(a^v)*0x9e3779b97f4a7c15ull;return a^(a>>32);}
inline std::uint64_t sum(const char* p,size_t n){std::uint64_t h[4]={5,6,7,8};size_t i=0;for(;i+32<=n;i+=32)for(int k=0;k<4;++k){std::uint64_t v;std::memcpy(&v,p+i+8*size_t(k),8);h[k]=step(h[k],v);}
    if(i<n){char last[32]={};std::memcpy(last,p+i,n-i);for(int k=0;k<4;++k){std::uint64_t v;std::memcpy(&v,last+8*size_t(k),8);h[k]=step(h[k],v);}}std::uint64_t a=n;for(auto q:h)a=step(a,q);return a;}
inline std::string key(){std::string s=std::string(CIV_CABLE_SOURCE)+"\n";const std::string all=CIV_CABLE_SWITCHES;for(size_t a=0;a<all.size();){size_t b=all.find(' ',a);if(b==std::string::npos)b=all.size();const std::string n=all.substr(a,b-a);if(const char* v=std::getenv(n.c_str())){const char* q=v;for(const char* c=v;*c;++c)if(*c=='/'&&c[1])q=c+1;s+=n+"="+q+"\n";}a=b+1;}return s;}
struct Head {char word[8];std::uint64_t key,bytes,sum;};static_assert(sizeof(Head)==32);
struct Out {static constexpr bool reading=false;std::vector<char> b;bool ok=true;void raw(const void* p,size_t n){const char* q=static_cast<const char*>(p);b.insert(b.end(),q,q+n);}size_t count(size_t n,size_t){const std::uint64_t k=n;raw(&k,8);return n;}};
struct In {static constexpr bool reading=true;std::vector<char> b;size_t at=0;bool ok=true;void raw(void* p,size_t n){if(!ok||n>b.size()-at){ok=false;std::memset(p,0,n);return;}std::memcpy(p,b.data()+at,n);at+=n;}size_t count(size_t,size_t each){std::uint64_t k=0;raw(&k,8);if(!ok||k>(b.size()-at)/each){ok=false;return 0;}return size_t(k);}};
template<class A,class T> void flat(A& a,std::vector<T>& v){const size_t n=a.count(v.size(),sizeof(T));if constexpr(A::reading)v=std::vector<T>(n);if(n)a.raw(v.data(),n*sizeof(T));}
template<class A,class M> void map(A& a,M& m){a.raw(&m.nx,sizeof m.nx);a.raw(&m.nz,sizeof m.nz);const size_t n=a.count(m.level.size(),8);if constexpr(A::reading){m.level.clear();m.level.resize(n);}for(auto& l:m.level)flat(a,l);}
template<class A,class V> void maps(A& a,V& v){const size_t n=a.count(v.size(),16);if constexpr(A::reading)v=V(n);for(auto& m:v)map(a,m);}
// Everything maps(), mapBulk(), mapSides() and prepareReturn() leave behind.
template<class A,class W> void all(A& a,W& w){
    for(auto& m:w.tileMap)map(a,m);for(auto& m:w.hullMap)map(a,m);maps(a,w.landMap);maps(a,w.homeMap);maps(a,w.bulkMap);maps(a,w.sideMap);
    const size_t n=a.count(w.patch.size(),64);if constexpr(A::reading){w.patch.clear();w.patch.resize(n);}for(auto& q:w.patch){for(double* d:{&q.at.x,&q.at.y,&q.at.z,&q.n.x,&q.n.y,&q.n.z,&q.area,&q.back})a.raw(d,8);}
    const size_t k=a.count(w.view.size(),8);if constexpr(A::reading){w.view.clear();w.view.resize(k);}for(auto& v:w.view){const size_t c=a.count(v.size(),8);if constexpr(A::reading)v.assign(c,{0,0.f});for(auto& e:v){a.raw(&e.first,4);a.raw(&e.second,4);}}
}
inline std::string name(){const std::string k=key();char t[64];std::snprintf(t,sizeof t,"/wheel-%016llx.pictures",(unsigned long long)sum(k.data(),k.size()));return folder()+std::string(t);}
template<class W> bool read(W& w){
    if(!folder())return false;const std::string n=name(),k=key();std::FILE* f=std::fopen(n.c_str(),"rb");if(!f)return false;const auto no=[&](const char* why){std::fclose(f);std::fprintf(stderr,"WHEELSTORE: %s %s, calculated instead\n",n.c_str(),why);return false;};
    Head h;struct stat s;if(::fstat(::fileno(f),&s)!=0||std::fread(&h,sizeof h,1,f)!=1||std::memcmp(h.word,"PERIWHEE",8))return no("is no store of the wheel");if(h.key!=k.size()||std::uint64_t(s.st_size)!=sizeof h+h.key+h.bytes)return no("has another size");
    std::string has(size_t(h.key),0);if(std::fread(has.data(),1,has.size(),f)!=has.size()||has!=k)return no("belongs to other source or settings");In a;a.b.resize(size_t(h.bytes));if(std::fread(a.b.data(),1,a.b.size(),f)!=a.b.size()||sum(a.b.data(),a.b.size())!=h.sum)return no("is damaged");
    auto old=std::make_unique<Out>();all(*old,w);all(a,w);if(!a.ok||a.at!=a.b.size()){In back;back.b=std::move(old->b);all(back,w);return no("does not fit");}std::fclose(f);::utimensat(AT_FDCWD,n.c_str(),nullptr,0);std::fprintf(stderr,"WHEELSTORE: pictures of the wheel read, %.1f MB\n",double(h.bytes)/1e6);return true;
}
template<class W> void write(W& w){
    if(!folder())return;const std::string dir=folder(),n=name(),k=key(),part=n+"."+std::to_string(::getpid())+".part";for(size_t i=1;i<=dir.size();++i)if(i==dir.size()||dir[i]=='/')::mkdir(dir.substr(0,i).c_str(),0755);
    Out o;all(o,w);struct statvfs v;bool ok=::statvfs(dir.c_str(),&v)==0&&std::uint64_t(v.f_bavail)*v.f_frsize>o.b.size()+(std::uint64_t(10)<<30);
    // Older versions are never deleted: the release before needs its own for the way back.
    if(ok){Head h;std::memcpy(h.word,"PERIWHEE",8);h.key=k.size();h.bytes=o.b.size();h.sum=sum(o.b.data(),o.b.size());std::FILE* f=std::fopen(part.c_str(),"wb");ok=f&&std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(k.data(),1,k.size(),f)==k.size()&&std::fwrite(o.b.data(),1,o.b.size(),f)==o.b.size();if(f)ok=std::fclose(f)==0&&ok;ok=ok&&std::rename(part.c_str(),n.c_str())==0;if(!ok&&f)::unlink(part.c_str());}
    std::fprintf(stderr,"WHEELSTORE: %s %s, %.1f MB\n",n.c_str(),ok?"written":"NOT written",double(o.b.size())/1e6);
}
}
