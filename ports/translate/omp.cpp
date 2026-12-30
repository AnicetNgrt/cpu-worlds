// Clang OpenMP entry points used by the production module, backed by
// the same GNU OpenMP team and loop runtime as the native C++ executable.
#include <omp.h>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <array>
extern "C" {
 void GOMP_parallel(void(*)(void*),void*,unsigned,unsigned);
 void GOMP_barrier();
 bool GOMP_single_start();
 void GOMP_critical_name_start(void**);
 void GOMP_critical_name_end(void**);
 bool GOMP_loop_dynamic_start(long,long,long,long,long*,long*);
 bool GOMP_loop_dynamic_next(long*,long*);
 void GOMP_loop_end_nowait();
}
namespace {
constexpr unsigned capacity=64;
struct Region {
 void(*entry)();
 unsigned n;
 void* data[capacity];
};
template<size_t> using Arg=void*;
template<size_t... I> void run(Region &r,std::index_sequence<I...>){
 int tid=omp_get_thread_num(),local=tid;
 using Fn=void(*)(int*,int*,Arg<I>...);
 reinterpret_cast<Fn>(r.entry)(&tid,&local,r.data[I]...);
}
template<size_t... I> void launch(Region&r,std::index_sequence<I...>){
 using Call=void(*)(Region&);
 static constexpr Call functions[]={ (+[](Region&x){run(x,std::make_index_sequence<I>{});})... };
 functions[r.n](r);
}
void team(void*p){
 auto &r=*static_cast<Region*>(p);
 launch(r,std::make_index_sequence<capacity+1>{});
}
template<class T,class S>
void assignStatic(int kind,int*last,T*lower,T*upper,S*stride,S increment,S chunk){
 if(increment!=1)std::abort();
 int num=omp_get_num_threads(),id=omp_get_thread_num();
 int64_t lo=*lower,hi=*upper;
 int64_t n=hi>=lo?hi-lo+1:0;
 if((kind&0xffff)==33) {
   if(chunk<1) std::abort();
   const int64_t begin=lo+id*int64_t(chunk);
   *last=n>0&&((n-1)/chunk)%num==id;
   *lower=static_cast<T>(begin);
   *upper=static_cast<T>(begin+chunk-1);
   *stride=static_cast<S>(num*int64_t(chunk));
   return;
 }
 if((kind&0xffff)!=34)std::abort();
 int64_t base=n/num,remainder=n%num;
 int64_t start=lo+id*base+(id<remainder?id:remainder);
 int64_t count=base+(id<remainder);
 *last=(count>0&&start+count-1==hi);
 *lower=static_cast<T>(start);
 *upper=static_cast<T>(start+count-1);
 *stride=static_cast<S>(n);
}
struct Dynamic {
 long start,stop,limit;
 bool ok,pending;
};
thread_local Dynamic work;
template<class T,class S>void startDispatch(int kind,T first,T last,S step,S chunk){
 if((kind&0xffff)!=35||step!=1||chunk<1)std::abort();
 work.limit=long(last)+1;
 work.ok=GOMP_loop_dynamic_start(first,work.limit,step,chunk,&work.start,&work.stop);
 work.pending=true;
}
template<class T,class S>int nextDispatch(int*last,T*lower,T*upper,S*stride){
 if(!work.pending)work.ok=GOMP_loop_dynamic_next(&work.start,&work.stop);
 work.pending=false;
 if(!work.ok){GOMP_loop_end_nowait();return 0;}
 *last=(work.stop==work.limit);
 *lower=static_cast<T>(work.start);
 *upper=static_cast<T>(work.stop-1);
 *stride=1;
 return 1;
}
}
static thread_local unsigned wanted; // threads of the next team, 0 if the program did not say
extern "C" void __kmpc_push_num_threads(void*,int,int count){wanted=unsigned(count);}
extern "C" void __kmpc_fork_call(void*,int count,void(*fn)(),...){
 if(count<0||unsigned(count)>capacity)std::abort();
 Region r;r.n=unsigned(count);r.entry=fn;
 va_list list;va_start(list,fn);
 for(int i=0;i<count;++i)r.data[i]=va_arg(list,void*);
 va_end(list);
 GOMP_parallel(team,&r,std::exchange(wanted,0),0);
}
extern "C" void __kmpc_for_static_fini(void*,int){}
extern "C" void __kmpc_barrier(void*,int){GOMP_barrier();}
extern "C" int __kmpc_global_thread_num(void*){return omp_get_thread_num();}
#define RUNTIME(T,S,N) \
extern "C" void __kmpc_for_static_init_##N(void*,int,int kind,int*l,T*lo,T*hi,S*stride,S inc,S chunk){ \
 assignStatic(kind,l,lo,hi,stride,inc,chunk); \
} \
extern "C" void __kmpc_dispatch_init_##N(void*,int,int kind,T lo,T hi,S inc,S chunk){ \
 startDispatch(kind,lo,hi,inc,chunk); \
} \
extern "C" int __kmpc_dispatch_next_##N(void*,int,int*l,T*lo,T*hi,S*stride){ \
 return nextDispatch(l,lo,hi,stride); \
}
RUNTIME(int32_t,int32_t,4)
RUNTIME(uint32_t,int32_t,4u)
RUNTIME(int64_t,int64_t,8)
RUNTIME(uint64_t,int64_t,8u)

extern "C" int __kmpc_single(void*,int) {return GOMP_single_start();}
extern "C" void __kmpc_end_single(void*,int) {}
extern "C" void __kmpc_critical(void*,int,void** lock){GOMP_critical_name_start(lock);}
extern "C" void __kmpc_end_critical(void*,int,void** lock){GOMP_critical_name_end(lock);}
extern "C" int __kmpc_reduce_nowait(void*,int,int,size_t,void*,void(*)(void*,void*),void** lock){
 GOMP_critical_name_start(lock);
 return 1;
}
extern "C" void __kmpc_end_reduce_nowait(void*,int,void** lock){GOMP_critical_name_end(lock);}
extern "C" int __kmpc_reduce(void*,int,int,size_t,void*,void(*)(void*,void*),void** lock){
 GOMP_critical_name_start(lock);
 return 1;
}
extern "C" void __kmpc_end_reduce(void*,int,void** lock){GOMP_critical_name_end(lock);GOMP_barrier();}
