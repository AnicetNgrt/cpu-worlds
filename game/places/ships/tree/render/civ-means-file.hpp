#pragma once
// The stored means of materials (walls, paving, metal) of a place from a file instead of calculated at every start.
// They depend on the source only (the weather is a constant), so the file belongs to one version of the source: PERI_CIV_MEANS_SOURCE, set by put-means.py.
// They also follow the switches the material files read (finer grain, plaster wear, fine stone): PERI_CIV_MEANS_SWITCHES, collected by put-means.py. Their values here and now are part of the key; of a path only the last name, for the folder changes with every release.
// PERI_CIV_AVERAGESFILE=FILE reads it, PERI_CIV_AVERAGESWRITE=FILE writes it after they were calculated. Neither set: nothing here is done.
// A file that is missing, cut, changed or of another source is left alone with one line in the log, and the means are calculated as before.
// The ocean city has PERI_CIV_MEANSFILE / PERI_CIV_MEANSWRITE of its own in another format: the names here must differ, or it writes over this file (23 Dec, means1).
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "civ-means-key.hpp"
namespace civ::meansfile {
struct Head {char word[8]={'M','E','A','N','S','0','1',0};char source[72]={};std::uint64_t aged=0,bytes=0,sum=0;};
inline std::uint64_t sum(const std::vector<float>& v){std::uint64_t h=1469598103934665603ull;for(float f:v){std::uint32_t x;static_assert(sizeof x==sizeof f);__builtin_memcpy(&x,&f,4);h=(h^x)*1099511628211ull;h^=h>>29;}return h;}
// Older places (ark, harbour ship) have no weather in their means: nothing grown there.
template<class M> auto agedOf(int)->decltype(bool(M::aged())){return M::aged();}
template<class M> bool agedOf(long){return false;}
// Every number of the three tables in one order; io(float&) and flag(bool&) either take or give.
template<class S,class R> auto grown(S& s,R& row,int)->decltype((void)s.onWall.grown){for(int i=0;i<S::walls;++i)for(auto& r:s.onWall.grown[size_t(i)])row(r);}
template<class S,class R> void grown(S&,R&,long){}
template<class S,class F,class B> void each(S& s,bool aged,F io,B flag){
    const auto row=[&](auto& r){flag(r.on);for(auto& a:r.at)for(auto& b:a)for(auto& m:b){for(float& c:m.c)io(c);io(m.rough);io(m.metal);}};
    for(auto& r:s.onWall.row)row(r);
    if(aged)grown<S>(s,row,0);
    for(bool& b:s.onWay.on)flag(b);for(auto& a:s.onWay.at)for(auto& b:a)for(auto& m:b){for(float& c:m.c)io(c);io(m.rough);io(m.metal);}
    for(bool& b:s.onMetal.on)flag(b);for(auto& a:s.onMetal.at)for(auto& b:a)for(auto& c:b)for(auto& m:c){for(float& v:m.own)io(v);io(m.grey);for(float& v:m.plus)io(v);io(m.rough);io(m.metal);}
}
template<class S> std::vector<float> flat(S& s,bool aged){std::vector<float> v;each(s,aged,[&](float& f){v.push_back(f);},[&](bool& b){v.push_back(b?1.f:0.f);});return v;}
inline std::uint64_t switches(){std::uint64_t h=1469598103934665603ull;const auto add=[&](const char* q){for(;*q;++q)h=(h^std::uint64_t((unsigned char)*q))*1099511628211ull;h=(h^256)*1099511628211ull;};const std::string all=PERI_CIV_MEANS_SWITCHES;for(size_t a=0;a<all.size();){size_t b=all.find(' ',a);if(b==std::string::npos)b=all.size();const std::string n=all.substr(a,b-a);if(const char* v=std::getenv(n.c_str())){add(n.c_str());const char* q=v;for(const char* c=v;*c;++c)if(*c=='/'&&c[1])q=c+1;add(q);}a=b+1;}return h;}
inline Head head(const char* source,bool aged,const std::vector<float>& v){Head h;std::snprintf(h.source,sizeof h.source,"%s",source);h.aged=switches()<<1|std::uint64_t(aged);h.bytes=v.size()*4;h.sum=sum(v);return h;}
// True: the tables are complete. False: nothing in them was touched.
template<class S> bool load(S& s,bool aged,const char* source){
    const char* name=std::getenv("PERI_CIV_AVERAGESFILE");if(!name||!*name||(*name=='0'&&!name[1]))return false;      // 0: off, as in the ocean city
    static std::atomic<bool> tried{false};if(tried.exchange(true))return false;
    const auto no=[&](const char* why){std::fprintf(stderr,"PERI_CIV_AVERAGESFILE: %s %s, calculated instead\n",name,why);return false;};
    std::FILE* f=std::fopen(name,"rb");if(!f)return no("cannot be opened");
    Head h;const size_t want=flat(s,aged).size();std::vector<float> v(want);const bool whole=std::fread(&h,sizeof h,1,f)==1&&h.bytes==want*4&&std::fread(v.data(),4,want,f)==want&&std::fgetc(f)==EOF;std::fclose(f);
    if(!whole)return no("has another size");
    const Head q=head(source,aged,v);if(__builtin_memcmp(h.word,q.word,8)||__builtin_memcmp(h.source,q.source,sizeof h.source)||h.aged!=q.aged)return no("belongs to another source or other switches");
    if(h.sum!=q.sum)return no("is damaged");
    size_t i=0;each(s,aged,[&](float& x){x=v[i++];},[&](bool& b){b=v[i++]!=0;});std::fprintf(stderr,"PERI_CIV_AVERAGESFILE: means of materials read, %zu numbers\n",want);return true;
}
template<class S> void save(S& s,bool aged,const char* source){
    const char* name=std::getenv("PERI_CIV_AVERAGESWRITE");if(!name||!*name)return;
    const std::vector<float> v=flat(s,aged);const Head h=head(source,aged,v);const std::string part=std::string(name)+".part";std::FILE* f=std::fopen(part.c_str(),"wb");bool good=f&&std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(v.data(),4,v.size(),f)==v.size();if(f)good=!std::fclose(f)&&good;
    good=good&&!std::rename(part.c_str(),name);std::fprintf(stderr,"PERI_CIV_AVERAGESWRITE: %s %s\n",name,good?"written":"NOT written");
}
}
