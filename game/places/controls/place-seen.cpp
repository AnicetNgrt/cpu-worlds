#include <memory>
#include <cstddef>
#include <sys/types.h>
struct Camera;
extern "C" {void placeSeen(int);void* placeNew(int,size_t,size_t);void* placeMap(int,void*,size_t,int,int,int,off_t);int placeUnmap(int,void*,size_t);size_t placeRead(void*,size_t,size_t,void*);void* placeStream(void*,char*,long);}
extern "C" void* civ0_new(size_t n){return placeNew(0,n,16);}
extern "C" void* civ0_newv(size_t n){return placeNew(0,n,16);}
extern "C" void* civ0_newa(size_t n,size_t a){return placeNew(0,n,a);}
extern "C" void* civ0_newav(size_t n,size_t a){return placeNew(0,n,a);}
extern "C" void* civ0_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(0,a,n,p,f,d,o);}
extern "C" void* civ0_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(0,a,n,p,f,d,o);}
extern "C" size_t civ0_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ0_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ0_munmap(void* p,size_t n){return placeUnmap(0,p,n);}
std::shared_ptr<const void> own0_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ0_prepare");
std::shared_ptr<const void> see0_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ0_prepare_seen");
std::shared_ptr<const void> see0_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(0);return own0_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own0_distant(const Camera&,const float*,const float*,float,float) __asm__("civ0_distant");
std::shared_ptr<const void> see0_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ0_distant_seen");
std::shared_ptr<const void> see0_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(0);return own0_distant(c,a,b,x,y);}
extern "C" void* civ1_new(size_t n){return placeNew(1,n,16);}
extern "C" void* civ1_newv(size_t n){return placeNew(1,n,16);}
extern "C" void* civ1_newa(size_t n,size_t a){return placeNew(1,n,a);}
extern "C" void* civ1_newav(size_t n,size_t a){return placeNew(1,n,a);}
extern "C" void* civ1_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(1,a,n,p,f,d,o);}
extern "C" void* civ1_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(1,a,n,p,f,d,o);}
extern "C" size_t civ1_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ1_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ1_munmap(void* p,size_t n){return placeUnmap(1,p,n);}
std::shared_ptr<const void> own1_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ1_prepare");
std::shared_ptr<const void> see1_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ1_prepare_seen");
std::shared_ptr<const void> see1_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(1);return own1_prepare(c,a,b,x,y);}
extern "C" void* civ2_new(size_t n){return placeNew(2,n,16);}
extern "C" void* civ2_newv(size_t n){return placeNew(2,n,16);}
extern "C" void* civ2_newa(size_t n,size_t a){return placeNew(2,n,a);}
extern "C" void* civ2_newav(size_t n,size_t a){return placeNew(2,n,a);}
extern "C" void* civ2_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(2,a,n,p,f,d,o);}
extern "C" void* civ2_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(2,a,n,p,f,d,o);}
extern "C" size_t civ2_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ2_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ2_munmap(void* p,size_t n){return placeUnmap(2,p,n);}
std::shared_ptr<const void> own2_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ2_prepare");
std::shared_ptr<const void> see2_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ2_prepare_seen");
std::shared_ptr<const void> see2_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(2);return own2_prepare(c,a,b,x,y);}
extern "C" void* civ3_new(size_t n){return placeNew(3,n,16);}
extern "C" void* civ3_newv(size_t n){return placeNew(3,n,16);}
extern "C" void* civ3_newa(size_t n,size_t a){return placeNew(3,n,a);}
extern "C" void* civ3_newav(size_t n,size_t a){return placeNew(3,n,a);}
extern "C" void* civ3_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(3,a,n,p,f,d,o);}
extern "C" void* civ3_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(3,a,n,p,f,d,o);}
extern "C" size_t civ3_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ3_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ3_munmap(void* p,size_t n){return placeUnmap(3,p,n);}
std::shared_ptr<const void> own3_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ3_prepare");
std::shared_ptr<const void> see3_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ3_prepare_seen");
std::shared_ptr<const void> see3_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(3);return own3_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own3_distant(const Camera&,const float*,const float*,float,float) __asm__("civ3_distant");
std::shared_ptr<const void> see3_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ3_distant_seen");
std::shared_ptr<const void> see3_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(3);return own3_distant(c,a,b,x,y);}
extern "C" void* civ4_new(size_t n){return placeNew(4,n,16);}
extern "C" void* civ4_newv(size_t n){return placeNew(4,n,16);}
extern "C" void* civ4_newa(size_t n,size_t a){return placeNew(4,n,a);}
extern "C" void* civ4_newav(size_t n,size_t a){return placeNew(4,n,a);}
extern "C" void* civ4_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(4,a,n,p,f,d,o);}
extern "C" void* civ4_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(4,a,n,p,f,d,o);}
extern "C" size_t civ4_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ4_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ4_munmap(void* p,size_t n){return placeUnmap(4,p,n);}
std::shared_ptr<const void> own4_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ4_prepare");
std::shared_ptr<const void> see4_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ4_prepare_seen");
std::shared_ptr<const void> see4_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(4);return own4_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own4_distant(const Camera&,const float*,const float*,float,float) __asm__("civ4_distant");
std::shared_ptr<const void> see4_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ4_distant_seen");
std::shared_ptr<const void> see4_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(4);return own4_distant(c,a,b,x,y);}
extern "C" void* civ5_new(size_t n){return placeNew(5,n,16);}
extern "C" void* civ5_newv(size_t n){return placeNew(5,n,16);}
extern "C" void* civ5_newa(size_t n,size_t a){return placeNew(5,n,a);}
extern "C" void* civ5_newav(size_t n,size_t a){return placeNew(5,n,a);}
extern "C" void* civ5_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(5,a,n,p,f,d,o);}
extern "C" void* civ5_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(5,a,n,p,f,d,o);}
extern "C" size_t civ5_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ5_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ5_munmap(void* p,size_t n){return placeUnmap(5,p,n);}
std::shared_ptr<const void> own5_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ5_prepare");
std::shared_ptr<const void> see5_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ5_prepare_seen");
std::shared_ptr<const void> see5_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(5);return own5_prepare(c,a,b,x,y);}
extern "C" void* civ6_new(size_t n){return placeNew(6,n,16);}
extern "C" void* civ6_newv(size_t n){return placeNew(6,n,16);}
extern "C" void* civ6_newa(size_t n,size_t a){return placeNew(6,n,a);}
extern "C" void* civ6_newav(size_t n,size_t a){return placeNew(6,n,a);}
extern "C" void* civ6_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(6,a,n,p,f,d,o);}
extern "C" void* civ6_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(6,a,n,p,f,d,o);}
extern "C" size_t civ6_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ6_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ6_munmap(void* p,size_t n){return placeUnmap(6,p,n);}
std::shared_ptr<const void> own6_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ6_prepare");
std::shared_ptr<const void> see6_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ6_prepare_seen");
std::shared_ptr<const void> see6_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(6);return own6_prepare(c,a,b,x,y);}
extern "C" void* civ7_new(size_t n){return placeNew(7,n,16);}
extern "C" void* civ7_newv(size_t n){return placeNew(7,n,16);}
extern "C" void* civ7_newa(size_t n,size_t a){return placeNew(7,n,a);}
extern "C" void* civ7_newav(size_t n,size_t a){return placeNew(7,n,a);}
extern "C" void* civ7_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(7,a,n,p,f,d,o);}
extern "C" void* civ7_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(7,a,n,p,f,d,o);}
extern "C" size_t civ7_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ7_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ7_munmap(void* p,size_t n){return placeUnmap(7,p,n);}
std::shared_ptr<const void> own7_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ7_prepare");
std::shared_ptr<const void> see7_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ7_prepare_seen");
std::shared_ptr<const void> see7_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(7);return own7_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own7_distant(const Camera&,const float*,const float*,float,float) __asm__("civ7_distant");
std::shared_ptr<const void> see7_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ7_distant_seen");
std::shared_ptr<const void> see7_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(7);return own7_distant(c,a,b,x,y);}
extern "C" void* civ8_new(size_t n){return placeNew(8,n,16);}
extern "C" void* civ8_newv(size_t n){return placeNew(8,n,16);}
extern "C" void* civ8_newa(size_t n,size_t a){return placeNew(8,n,a);}
extern "C" void* civ8_newav(size_t n,size_t a){return placeNew(8,n,a);}
extern "C" void* civ8_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(8,a,n,p,f,d,o);}
extern "C" void* civ8_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(8,a,n,p,f,d,o);}
extern "C" size_t civ8_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ8_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ8_munmap(void* p,size_t n){return placeUnmap(8,p,n);}
std::shared_ptr<const void> own8_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ8_prepare");
std::shared_ptr<const void> see8_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ8_prepare_seen");
std::shared_ptr<const void> see8_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(8);return own8_prepare(c,a,b,x,y);}
extern "C" void* civ9_new(size_t n){return placeNew(9,n,16);}
extern "C" void* civ9_newv(size_t n){return placeNew(9,n,16);}
extern "C" void* civ9_newa(size_t n,size_t a){return placeNew(9,n,a);}
extern "C" void* civ9_newav(size_t n,size_t a){return placeNew(9,n,a);}
extern "C" void* civ9_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(9,a,n,p,f,d,o);}
extern "C" void* civ9_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(9,a,n,p,f,d,o);}
extern "C" size_t civ9_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ9_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ9_munmap(void* p,size_t n){return placeUnmap(9,p,n);}
std::shared_ptr<const void> own9_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ9_prepare");
std::shared_ptr<const void> see9_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ9_prepare_seen");
std::shared_ptr<const void> see9_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(9);return own9_prepare(c,a,b,x,y);}
extern "C" void* civ10_new(size_t n){return placeNew(10,n,16);}
extern "C" void* civ10_newv(size_t n){return placeNew(10,n,16);}
extern "C" void* civ10_newa(size_t n,size_t a){return placeNew(10,n,a);}
extern "C" void* civ10_newav(size_t n,size_t a){return placeNew(10,n,a);}
extern "C" void* civ10_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(10,a,n,p,f,d,o);}
extern "C" void* civ10_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(10,a,n,p,f,d,o);}
extern "C" size_t civ10_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ10_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ10_munmap(void* p,size_t n){return placeUnmap(10,p,n);}
std::shared_ptr<const void> own10_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ10_prepare");
std::shared_ptr<const void> see10_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ10_prepare_seen");
std::shared_ptr<const void> see10_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(10);return own10_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own10_distant(const Camera&,const float*,const float*,float,float) __asm__("civ10_distant");
std::shared_ptr<const void> see10_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ10_distant_seen");
std::shared_ptr<const void> see10_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(10);return own10_distant(c,a,b,x,y);}
extern "C" void* civ11_new(size_t n){return placeNew(11,n,16);}
extern "C" void* civ11_newv(size_t n){return placeNew(11,n,16);}
extern "C" void* civ11_newa(size_t n,size_t a){return placeNew(11,n,a);}
extern "C" void* civ11_newav(size_t n,size_t a){return placeNew(11,n,a);}
extern "C" void* civ11_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(11,a,n,p,f,d,o);}
extern "C" void* civ11_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(11,a,n,p,f,d,o);}
extern "C" size_t civ11_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ11_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ11_munmap(void* p,size_t n){return placeUnmap(11,p,n);}
std::shared_ptr<const void> own11_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ11_prepare");
std::shared_ptr<const void> see11_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ11_prepare_seen");
std::shared_ptr<const void> see11_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(11);return own11_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own11_distant(const Camera&,const float*,const float*,float,float) __asm__("civ11_distant");
std::shared_ptr<const void> see11_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ11_distant_seen");
std::shared_ptr<const void> see11_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(11);return own11_distant(c,a,b,x,y);}
extern "C" void* civ12_new(size_t n){return placeNew(12,n,16);}
extern "C" void* civ12_newv(size_t n){return placeNew(12,n,16);}
extern "C" void* civ12_newa(size_t n,size_t a){return placeNew(12,n,a);}
extern "C" void* civ12_newav(size_t n,size_t a){return placeNew(12,n,a);}
extern "C" void* civ12_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(12,a,n,p,f,d,o);}
extern "C" void* civ12_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(12,a,n,p,f,d,o);}
extern "C" size_t civ12_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ12_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ12_munmap(void* p,size_t n){return placeUnmap(12,p,n);}
std::shared_ptr<const void> own12_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ12_prepare");
std::shared_ptr<const void> see12_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ12_prepare_seen");
std::shared_ptr<const void> see12_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(12);return own12_prepare(c,a,b,x,y);}
extern "C" void* civ13_new(size_t n){return placeNew(13,n,16);}
extern "C" void* civ13_newv(size_t n){return placeNew(13,n,16);}
extern "C" void* civ13_newa(size_t n,size_t a){return placeNew(13,n,a);}
extern "C" void* civ13_newav(size_t n,size_t a){return placeNew(13,n,a);}
extern "C" void* civ13_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(13,a,n,p,f,d,o);}
extern "C" void* civ13_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(13,a,n,p,f,d,o);}
extern "C" size_t civ13_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ13_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ13_munmap(void* p,size_t n){return placeUnmap(13,p,n);}
std::shared_ptr<const void> own13_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ13_prepare");
std::shared_ptr<const void> see13_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ13_prepare_seen");
std::shared_ptr<const void> see13_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(13);return own13_prepare(c,a,b,x,y);}
extern "C" void* civ14_new(size_t n){return placeNew(14,n,16);}
extern "C" void* civ14_newv(size_t n){return placeNew(14,n,16);}
extern "C" void* civ14_newa(size_t n,size_t a){return placeNew(14,n,a);}
extern "C" void* civ14_newav(size_t n,size_t a){return placeNew(14,n,a);}
extern "C" void* civ14_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(14,a,n,p,f,d,o);}
extern "C" void* civ14_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(14,a,n,p,f,d,o);}
extern "C" size_t civ14_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ14_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ14_munmap(void* p,size_t n){return placeUnmap(14,p,n);}
std::shared_ptr<const void> own14_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ14_prepare");
std::shared_ptr<const void> see14_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ14_prepare_seen");
std::shared_ptr<const void> see14_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(14);return own14_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own14_distant(const Camera&,const float*,const float*,float,float) __asm__("civ14_distant");
std::shared_ptr<const void> see14_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ14_distant_seen");
std::shared_ptr<const void> see14_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(14);return own14_distant(c,a,b,x,y);}
extern "C" void* civ15_new(size_t n){return placeNew(15,n,16);}
extern "C" void* civ15_newv(size_t n){return placeNew(15,n,16);}
extern "C" void* civ15_newa(size_t n,size_t a){return placeNew(15,n,a);}
extern "C" void* civ15_newav(size_t n,size_t a){return placeNew(15,n,a);}
extern "C" void* civ15_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(15,a,n,p,f,d,o);}
extern "C" void* civ15_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(15,a,n,p,f,d,o);}
extern "C" size_t civ15_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ15_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ15_munmap(void* p,size_t n){return placeUnmap(15,p,n);}
std::shared_ptr<const void> own15_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ15_prepare");
std::shared_ptr<const void> see15_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ15_prepare_seen");
std::shared_ptr<const void> see15_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(15);return own15_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own15_distant(const Camera&,const float*,const float*,float,float) __asm__("civ15_distant");
std::shared_ptr<const void> see15_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ15_distant_seen");
std::shared_ptr<const void> see15_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(15);return own15_distant(c,a,b,x,y);}
extern "C" void* civ16_new(size_t n){return placeNew(16,n,16);}
extern "C" void* civ16_newv(size_t n){return placeNew(16,n,16);}
extern "C" void* civ16_newa(size_t n,size_t a){return placeNew(16,n,a);}
extern "C" void* civ16_newav(size_t n,size_t a){return placeNew(16,n,a);}
extern "C" void* civ16_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(16,a,n,p,f,d,o);}
extern "C" void* civ16_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(16,a,n,p,f,d,o);}
extern "C" size_t civ16_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ16_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ16_munmap(void* p,size_t n){return placeUnmap(16,p,n);}
std::shared_ptr<const void> own16_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ16_prepare");
std::shared_ptr<const void> see16_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ16_prepare_seen");
std::shared_ptr<const void> see16_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(16);return own16_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own16_distant(const Camera&,const float*,const float*,float,float) __asm__("civ16_distant");
std::shared_ptr<const void> see16_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ16_distant_seen");
std::shared_ptr<const void> see16_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(16);return own16_distant(c,a,b,x,y);}
extern "C" void* civ17_new(size_t n){return placeNew(17,n,16);}
extern "C" void* civ17_newv(size_t n){return placeNew(17,n,16);}
extern "C" void* civ17_newa(size_t n,size_t a){return placeNew(17,n,a);}
extern "C" void* civ17_newav(size_t n,size_t a){return placeNew(17,n,a);}
extern "C" void* civ17_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(17,a,n,p,f,d,o);}
extern "C" void* civ17_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(17,a,n,p,f,d,o);}
extern "C" size_t civ17_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ17_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ17_munmap(void* p,size_t n){return placeUnmap(17,p,n);}
std::shared_ptr<const void> own17_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ17_prepare");
std::shared_ptr<const void> see17_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ17_prepare_seen");
std::shared_ptr<const void> see17_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(17);return own17_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own17_distant(const Camera&,const float*,const float*,float,float) __asm__("civ17_distant");
std::shared_ptr<const void> see17_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ17_distant_seen");
std::shared_ptr<const void> see17_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(17);return own17_distant(c,a,b,x,y);}
extern "C" void* civ18_new(size_t n){return placeNew(18,n,16);}
extern "C" void* civ18_newv(size_t n){return placeNew(18,n,16);}
extern "C" void* civ18_newa(size_t n,size_t a){return placeNew(18,n,a);}
extern "C" void* civ18_newav(size_t n,size_t a){return placeNew(18,n,a);}
extern "C" void* civ18_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(18,a,n,p,f,d,o);}
extern "C" void* civ18_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(18,a,n,p,f,d,o);}
extern "C" size_t civ18_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ18_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ18_munmap(void* p,size_t n){return placeUnmap(18,p,n);}
std::shared_ptr<const void> own18_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ18_prepare");
std::shared_ptr<const void> see18_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ18_prepare_seen");
std::shared_ptr<const void> see18_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(18);return own18_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own18_distant(const Camera&,const float*,const float*,float,float) __asm__("civ18_distant");
std::shared_ptr<const void> see18_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ18_distant_seen");
std::shared_ptr<const void> see18_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(18);return own18_distant(c,a,b,x,y);}
extern "C" void* civ19_new(size_t n){return placeNew(19,n,16);}
extern "C" void* civ19_newv(size_t n){return placeNew(19,n,16);}
extern "C" void* civ19_newa(size_t n,size_t a){return placeNew(19,n,a);}
extern "C" void* civ19_newav(size_t n,size_t a){return placeNew(19,n,a);}
extern "C" void* civ19_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(19,a,n,p,f,d,o);}
extern "C" void* civ19_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(19,a,n,p,f,d,o);}
extern "C" size_t civ19_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ19_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ19_munmap(void* p,size_t n){return placeUnmap(19,p,n);}
std::shared_ptr<const void> own19_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ19_prepare");
std::shared_ptr<const void> see19_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ19_prepare_seen");
std::shared_ptr<const void> see19_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(19);return own19_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own19_distant(const Camera&,const float*,const float*,float,float) __asm__("civ19_distant");
std::shared_ptr<const void> see19_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ19_distant_seen");
std::shared_ptr<const void> see19_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(19);return own19_distant(c,a,b,x,y);}
extern "C" void* civ20_new(size_t n){return placeNew(20,n,16);}
extern "C" void* civ20_newv(size_t n){return placeNew(20,n,16);}
extern "C" void* civ20_newa(size_t n,size_t a){return placeNew(20,n,a);}
extern "C" void* civ20_newav(size_t n,size_t a){return placeNew(20,n,a);}
extern "C" void* civ20_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(20,a,n,p,f,d,o);}
extern "C" void* civ20_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(20,a,n,p,f,d,o);}
extern "C" size_t civ20_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ20_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ20_munmap(void* p,size_t n){return placeUnmap(20,p,n);}
std::shared_ptr<const void> own20_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ20_prepare");
std::shared_ptr<const void> see20_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ20_prepare_seen");
std::shared_ptr<const void> see20_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(20);return own20_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own20_distant(const Camera&,const float*,const float*,float,float) __asm__("civ20_distant");
std::shared_ptr<const void> see20_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ20_distant_seen");
std::shared_ptr<const void> see20_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(20);return own20_distant(c,a,b,x,y);}
extern "C" void* civ21_new(size_t n){return placeNew(21,n,16);}
extern "C" void* civ21_newv(size_t n){return placeNew(21,n,16);}
extern "C" void* civ21_newa(size_t n,size_t a){return placeNew(21,n,a);}
extern "C" void* civ21_newav(size_t n,size_t a){return placeNew(21,n,a);}
extern "C" void* civ21_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(21,a,n,p,f,d,o);}
extern "C" void* civ21_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(21,a,n,p,f,d,o);}
extern "C" size_t civ21_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ21_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ21_munmap(void* p,size_t n){return placeUnmap(21,p,n);}
std::shared_ptr<const void> own21_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ21_prepare");
std::shared_ptr<const void> see21_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ21_prepare_seen");
std::shared_ptr<const void> see21_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(21);return own21_prepare(c,a,b,x,y);}
extern "C" void* civ22_new(size_t n){return placeNew(22,n,16);}
extern "C" void* civ22_newv(size_t n){return placeNew(22,n,16);}
extern "C" void* civ22_newa(size_t n,size_t a){return placeNew(22,n,a);}
extern "C" void* civ22_newav(size_t n,size_t a){return placeNew(22,n,a);}
extern "C" void* civ22_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(22,a,n,p,f,d,o);}
extern "C" void* civ22_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(22,a,n,p,f,d,o);}
extern "C" size_t civ22_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ22_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ22_munmap(void* p,size_t n){return placeUnmap(22,p,n);}
std::shared_ptr<const void> own22_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ22_prepare");
std::shared_ptr<const void> see22_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ22_prepare_seen");
std::shared_ptr<const void> see22_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(22);return own22_prepare(c,a,b,x,y);}
extern "C" void* civ23_new(size_t n){return placeNew(23,n,16);}
extern "C" void* civ23_newv(size_t n){return placeNew(23,n,16);}
extern "C" void* civ23_newa(size_t n,size_t a){return placeNew(23,n,a);}
extern "C" void* civ23_newav(size_t n,size_t a){return placeNew(23,n,a);}
extern "C" void* civ23_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(23,a,n,p,f,d,o);}
extern "C" void* civ23_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(23,a,n,p,f,d,o);}
extern "C" size_t civ23_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ23_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ23_munmap(void* p,size_t n){return placeUnmap(23,p,n);}
std::shared_ptr<const void> own23_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ23_prepare");
std::shared_ptr<const void> see23_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ23_prepare_seen");
std::shared_ptr<const void> see23_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(23);return own23_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own23_distant(const Camera&,const float*,const float*,float,float) __asm__("civ23_distant");
std::shared_ptr<const void> see23_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ23_distant_seen");
std::shared_ptr<const void> see23_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(23);return own23_distant(c,a,b,x,y);}
extern "C" void* civ24_new(size_t n){return placeNew(24,n,16);}
extern "C" void* civ24_newv(size_t n){return placeNew(24,n,16);}
extern "C" void* civ24_newa(size_t n,size_t a){return placeNew(24,n,a);}
extern "C" void* civ24_newav(size_t n,size_t a){return placeNew(24,n,a);}
extern "C" void* civ24_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(24,a,n,p,f,d,o);}
extern "C" void* civ24_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(24,a,n,p,f,d,o);}
extern "C" size_t civ24_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ24_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ24_munmap(void* p,size_t n){return placeUnmap(24,p,n);}
std::shared_ptr<const void> own24_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ24_prepare");
std::shared_ptr<const void> see24_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ24_prepare_seen");
std::shared_ptr<const void> see24_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(24);return own24_prepare(c,a,b,x,y);}
extern "C" void* civ25_new(size_t n){return placeNew(25,n,16);}
extern "C" void* civ25_newv(size_t n){return placeNew(25,n,16);}
extern "C" void* civ25_newa(size_t n,size_t a){return placeNew(25,n,a);}
extern "C" void* civ25_newav(size_t n,size_t a){return placeNew(25,n,a);}
extern "C" void* civ25_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(25,a,n,p,f,d,o);}
extern "C" void* civ25_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(25,a,n,p,f,d,o);}
extern "C" size_t civ25_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ25_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ25_munmap(void* p,size_t n){return placeUnmap(25,p,n);}
std::shared_ptr<const void> own25_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ25_prepare");
std::shared_ptr<const void> see25_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ25_prepare_seen");
std::shared_ptr<const void> see25_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(25);return own25_prepare(c,a,b,x,y);}
extern "C" void* civ26_new(size_t n){return placeNew(26,n,16);}
extern "C" void* civ26_newv(size_t n){return placeNew(26,n,16);}
extern "C" void* civ26_newa(size_t n,size_t a){return placeNew(26,n,a);}
extern "C" void* civ26_newav(size_t n,size_t a){return placeNew(26,n,a);}
extern "C" void* civ26_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(26,a,n,p,f,d,o);}
extern "C" void* civ26_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(26,a,n,p,f,d,o);}
extern "C" size_t civ26_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ26_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ26_munmap(void* p,size_t n){return placeUnmap(26,p,n);}
std::shared_ptr<const void> own26_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ26_prepare");
std::shared_ptr<const void> see26_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ26_prepare_seen");
std::shared_ptr<const void> see26_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(26);return own26_prepare(c,a,b,x,y);}
extern "C" void* civ27_new(size_t n){return placeNew(27,n,16);}
extern "C" void* civ27_newv(size_t n){return placeNew(27,n,16);}
extern "C" void* civ27_newa(size_t n,size_t a){return placeNew(27,n,a);}
extern "C" void* civ27_newav(size_t n,size_t a){return placeNew(27,n,a);}
extern "C" void* civ27_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(27,a,n,p,f,d,o);}
extern "C" void* civ27_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(27,a,n,p,f,d,o);}
extern "C" size_t civ27_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ27_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ27_munmap(void* p,size_t n){return placeUnmap(27,p,n);}
std::shared_ptr<const void> own27_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ27_prepare");
std::shared_ptr<const void> see27_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ27_prepare_seen");
std::shared_ptr<const void> see27_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(27);return own27_prepare(c,a,b,x,y);}
extern "C" void* civ28_new(size_t n){return placeNew(28,n,16);}
extern "C" void* civ28_newv(size_t n){return placeNew(28,n,16);}
extern "C" void* civ28_newa(size_t n,size_t a){return placeNew(28,n,a);}
extern "C" void* civ28_newav(size_t n,size_t a){return placeNew(28,n,a);}
extern "C" void* civ28_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(28,a,n,p,f,d,o);}
extern "C" void* civ28_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(28,a,n,p,f,d,o);}
extern "C" size_t civ28_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ28_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ28_munmap(void* p,size_t n){return placeUnmap(28,p,n);}
std::shared_ptr<const void> own28_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ28_prepare");
std::shared_ptr<const void> see28_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ28_prepare_seen");
std::shared_ptr<const void> see28_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(28);return own28_prepare(c,a,b,x,y);}
extern "C" void* civ29_new(size_t n){return placeNew(29,n,16);}
extern "C" void* civ29_newv(size_t n){return placeNew(29,n,16);}
extern "C" void* civ29_newa(size_t n,size_t a){return placeNew(29,n,a);}
extern "C" void* civ29_newav(size_t n,size_t a){return placeNew(29,n,a);}
extern "C" void* civ29_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(29,a,n,p,f,d,o);}
extern "C" void* civ29_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(29,a,n,p,f,d,o);}
extern "C" size_t civ29_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ29_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ29_munmap(void* p,size_t n){return placeUnmap(29,p,n);}
std::shared_ptr<const void> own29_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ29_prepare");
std::shared_ptr<const void> see29_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ29_prepare_seen");
std::shared_ptr<const void> see29_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(29);return own29_prepare(c,a,b,x,y);}
extern "C" void* civ30_new(size_t n){return placeNew(30,n,16);}
extern "C" void* civ30_newv(size_t n){return placeNew(30,n,16);}
extern "C" void* civ30_newa(size_t n,size_t a){return placeNew(30,n,a);}
extern "C" void* civ30_newav(size_t n,size_t a){return placeNew(30,n,a);}
extern "C" void* civ30_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(30,a,n,p,f,d,o);}
extern "C" void* civ30_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(30,a,n,p,f,d,o);}
extern "C" size_t civ30_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ30_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ30_munmap(void* p,size_t n){return placeUnmap(30,p,n);}
std::shared_ptr<const void> own30_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ30_prepare");
std::shared_ptr<const void> see30_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ30_prepare_seen");
std::shared_ptr<const void> see30_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(30);return own30_prepare(c,a,b,x,y);}
extern "C" void* civ31_new(size_t n){return placeNew(31,n,16);}
extern "C" void* civ31_newv(size_t n){return placeNew(31,n,16);}
extern "C" void* civ31_newa(size_t n,size_t a){return placeNew(31,n,a);}
extern "C" void* civ31_newav(size_t n,size_t a){return placeNew(31,n,a);}
extern "C" void* civ31_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(31,a,n,p,f,d,o);}
extern "C" void* civ31_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(31,a,n,p,f,d,o);}
extern "C" size_t civ31_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ31_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ31_munmap(void* p,size_t n){return placeUnmap(31,p,n);}
std::shared_ptr<const void> own31_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ31_prepare");
std::shared_ptr<const void> see31_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ31_prepare_seen");
std::shared_ptr<const void> see31_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(31);return own31_prepare(c,a,b,x,y);}
extern "C" void* civ32_new(size_t n){return placeNew(32,n,16);}
extern "C" void* civ32_newv(size_t n){return placeNew(32,n,16);}
extern "C" void* civ32_newa(size_t n,size_t a){return placeNew(32,n,a);}
extern "C" void* civ32_newav(size_t n,size_t a){return placeNew(32,n,a);}
extern "C" void* civ32_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(32,a,n,p,f,d,o);}
extern "C" void* civ32_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(32,a,n,p,f,d,o);}
extern "C" size_t civ32_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ32_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ32_munmap(void* p,size_t n){return placeUnmap(32,p,n);}
std::shared_ptr<const void> own32_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ32_prepare");
std::shared_ptr<const void> see32_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ32_prepare_seen");
std::shared_ptr<const void> see32_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(32);return own32_prepare(c,a,b,x,y);}
extern "C" void* civ33_new(size_t n){return placeNew(33,n,16);}
extern "C" void* civ33_newv(size_t n){return placeNew(33,n,16);}
extern "C" void* civ33_newa(size_t n,size_t a){return placeNew(33,n,a);}
extern "C" void* civ33_newav(size_t n,size_t a){return placeNew(33,n,a);}
extern "C" void* civ33_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(33,a,n,p,f,d,o);}
extern "C" void* civ33_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(33,a,n,p,f,d,o);}
extern "C" size_t civ33_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ33_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ33_munmap(void* p,size_t n){return placeUnmap(33,p,n);}
std::shared_ptr<const void> own33_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ33_prepare");
std::shared_ptr<const void> see33_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ33_prepare_seen");
std::shared_ptr<const void> see33_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(33);return own33_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own33_distant(const Camera&,const float*,const float*,float,float) __asm__("civ33_distant");
std::shared_ptr<const void> see33_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ33_distant_seen");
std::shared_ptr<const void> see33_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(33);return own33_distant(c,a,b,x,y);}
extern "C" void* civ34_new(size_t n){return placeNew(34,n,16);}
extern "C" void* civ34_newv(size_t n){return placeNew(34,n,16);}
extern "C" void* civ34_newa(size_t n,size_t a){return placeNew(34,n,a);}
extern "C" void* civ34_newav(size_t n,size_t a){return placeNew(34,n,a);}
extern "C" void* civ34_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(34,a,n,p,f,d,o);}
extern "C" void* civ34_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(34,a,n,p,f,d,o);}
extern "C" size_t civ34_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ34_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ34_munmap(void* p,size_t n){return placeUnmap(34,p,n);}
std::shared_ptr<const void> own34_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ34_prepare");
std::shared_ptr<const void> see34_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ34_prepare_seen");
std::shared_ptr<const void> see34_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(34);return own34_prepare(c,a,b,x,y);}
extern "C" void* civ35_new(size_t n){return placeNew(35,n,16);}
extern "C" void* civ35_newv(size_t n){return placeNew(35,n,16);}
extern "C" void* civ35_newa(size_t n,size_t a){return placeNew(35,n,a);}
extern "C" void* civ35_newav(size_t n,size_t a){return placeNew(35,n,a);}
extern "C" void* civ35_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(35,a,n,p,f,d,o);}
extern "C" void* civ35_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(35,a,n,p,f,d,o);}
extern "C" size_t civ35_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ35_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ35_munmap(void* p,size_t n){return placeUnmap(35,p,n);}
std::shared_ptr<const void> own35_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ35_prepare");
std::shared_ptr<const void> see35_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ35_prepare_seen");
std::shared_ptr<const void> see35_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(35);return own35_prepare(c,a,b,x,y);}
extern "C" void* civ36_new(size_t n){return placeNew(36,n,16);}
extern "C" void* civ36_newv(size_t n){return placeNew(36,n,16);}
extern "C" void* civ36_newa(size_t n,size_t a){return placeNew(36,n,a);}
extern "C" void* civ36_newav(size_t n,size_t a){return placeNew(36,n,a);}
extern "C" void* civ36_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(36,a,n,p,f,d,o);}
extern "C" void* civ36_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(36,a,n,p,f,d,o);}
extern "C" size_t civ36_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ36_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ36_munmap(void* p,size_t n){return placeUnmap(36,p,n);}
std::shared_ptr<const void> own36_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ36_prepare");
std::shared_ptr<const void> see36_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ36_prepare_seen");
std::shared_ptr<const void> see36_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(36);return own36_prepare(c,a,b,x,y);}
std::shared_ptr<const void> own36_distant(const Camera&,const float*,const float*,float,float) __asm__("civ36_distant");
std::shared_ptr<const void> see36_distant(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ36_distant_seen");
std::shared_ptr<const void> see36_distant(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(36);return own36_distant(c,a,b,x,y);}
extern "C" void* civ37_new(size_t n){return placeNew(37,n,16);}
extern "C" void* civ37_newv(size_t n){return placeNew(37,n,16);}
extern "C" void* civ37_newa(size_t n,size_t a){return placeNew(37,n,a);}
extern "C" void* civ37_newav(size_t n,size_t a){return placeNew(37,n,a);}
extern "C" void* civ37_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(37,a,n,p,f,d,o);}
extern "C" void* civ37_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(37,a,n,p,f,d,o);}
extern "C" size_t civ37_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ37_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ37_munmap(void* p,size_t n){return placeUnmap(37,p,n);}
std::shared_ptr<const void> own37_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ37_prepare");
std::shared_ptr<const void> see37_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ37_prepare_seen");
std::shared_ptr<const void> see37_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(37);return own37_prepare(c,a,b,x,y);}
extern "C" void* civ38_new(size_t n){return placeNew(38,n,16);}
extern "C" void* civ38_newv(size_t n){return placeNew(38,n,16);}
extern "C" void* civ38_newa(size_t n,size_t a){return placeNew(38,n,a);}
extern "C" void* civ38_newav(size_t n,size_t a){return placeNew(38,n,a);}
extern "C" void* civ38_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(38,a,n,p,f,d,o);}
extern "C" void* civ38_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(38,a,n,p,f,d,o);}
extern "C" size_t civ38_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ38_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ38_munmap(void* p,size_t n){return placeUnmap(38,p,n);}
std::shared_ptr<const void> own38_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ38_prepare");
std::shared_ptr<const void> see38_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ38_prepare_seen");
std::shared_ptr<const void> see38_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(38);return own38_prepare(c,a,b,x,y);}
extern "C" void* civ39_new(size_t n){return placeNew(39,n,16);}
extern "C" void* civ39_newv(size_t n){return placeNew(39,n,16);}
extern "C" void* civ39_newa(size_t n,size_t a){return placeNew(39,n,a);}
extern "C" void* civ39_newav(size_t n,size_t a){return placeNew(39,n,a);}
extern "C" void* civ39_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(39,a,n,p,f,d,o);}
extern "C" void* civ39_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(39,a,n,p,f,d,o);}
extern "C" size_t civ39_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ39_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ39_munmap(void* p,size_t n){return placeUnmap(39,p,n);}
std::shared_ptr<const void> own39_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ39_prepare");
std::shared_ptr<const void> see39_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ39_prepare_seen");
std::shared_ptr<const void> see39_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(39);return own39_prepare(c,a,b,x,y);}
extern "C" void* civ40_new(size_t n){return placeNew(40,n,16);}
extern "C" void* civ40_newv(size_t n){return placeNew(40,n,16);}
extern "C" void* civ40_newa(size_t n,size_t a){return placeNew(40,n,a);}
extern "C" void* civ40_newav(size_t n,size_t a){return placeNew(40,n,a);}
extern "C" void* civ40_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(40,a,n,p,f,d,o);}
extern "C" void* civ40_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(40,a,n,p,f,d,o);}
extern "C" size_t civ40_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ40_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ40_munmap(void* p,size_t n){return placeUnmap(40,p,n);}
std::shared_ptr<const void> own40_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ40_prepare");
std::shared_ptr<const void> see40_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ40_prepare_seen");
std::shared_ptr<const void> see40_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(40);return own40_prepare(c,a,b,x,y);}
extern "C" void* civ41_new(size_t n){return placeNew(41,n,16);}
extern "C" void* civ41_newv(size_t n){return placeNew(41,n,16);}
extern "C" void* civ41_newa(size_t n,size_t a){return placeNew(41,n,a);}
extern "C" void* civ41_newav(size_t n,size_t a){return placeNew(41,n,a);}
extern "C" void* civ41_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(41,a,n,p,f,d,o);}
extern "C" void* civ41_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(41,a,n,p,f,d,o);}
extern "C" size_t civ41_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ41_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ41_munmap(void* p,size_t n){return placeUnmap(41,p,n);}
std::shared_ptr<const void> own41_prepare(const Camera&,const float*,const float*,float,float) __asm__("civ41_prepare");
std::shared_ptr<const void> see41_prepare(const Camera& c,const float* a,const float* b,float x,float y) __asm__("civ41_prepare_seen");
std::shared_ptr<const void> see41_prepare(const Camera& c,const float* a,const float* b,float x,float y){placeSeen(41);return own41_prepare(c,a,b,x,y);}
extern "C" void* civ500_new(size_t n){return placeNew(500,n,16);}
extern "C" void* civ500_newv(size_t n){return placeNew(500,n,16);}
extern "C" void* civ500_newa(size_t n,size_t a){return placeNew(500,n,a);}
extern "C" void* civ500_newav(size_t n,size_t a){return placeNew(500,n,a);}
extern "C" void* civ500_mmap(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(500,a,n,p,f,d,o);}
extern "C" void* civ500_mmap64(void* a,size_t n,int p,int f,int d,off_t o){return placeMap(500,a,n,p,f,d,o);}
extern "C" size_t civ500_fread(void* p,size_t a,size_t n,void* f){return placeRead(p,a,n,f);}
extern "C" void* civ500_stream(void* i,char* p,long n){return placeStream(i,p,n);}
extern "C" int civ500_munmap(void* p,size_t n){return placeUnmap(500,p,n);}
