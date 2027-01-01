// Each block of the shared cloud field can be requested by different tiles in any order.
// Extending a block must preserve all previously visible rows, down to the last bit.
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Hold the weather fixed so that only the length of the requested walk changes.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}
using namespace peri;
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to a packed cloud atlas.\n");return 2;}
    const double time=nearsky::sky().head.time;
    const V sun=norm(V(sunDir));
    constexpr int rows=airbank::cloudRows,fields=nearsky::fields;
    constexpr airbank::Fall levels{.0316f,.00749f,rows,false};
    // Sample one in every 43 blocks at each spacing, at three heights above the atmosphere.
    Camera c{};
    c.w=1920;c.h=1080;c.tanHalf=.55f;c.forward={0,0,-1};c.right={1,0,0};c.up={0,1,0};
    int wrong=0,checked=0;
    for(float altitude:{.16f,1.3f,3.8f})for(int step:{airbank::Coarse::step,airbank::Close::step,airbank::Fine::step}){
        const V p=V(0,0,10.f+altitude);
        const int nx=(c.w-1)/(step*4)+2,ny=(c.h-1)/(step*4)+2;
        #pragma omp parallel for schedule(dynamic) reduction(+:wrong,checked)
        for(int id=0;id<nx*ny;id+=43){
            const airbank::Rays r(c,step,id%nx,id/nx);
            const pelagic::Radial shell(10.f,altitude,-dot(p,r.d));
            const V foot=p+r.d*shell.pivot;
            const F impact=dot(foot,foot);
            if(!any((impact<sq(F(10.f+levels.top)))&(shell.pivot>0.f)))continue;
            F at[rows+1],shorter[(rows+1)*fields],all[(rows+1)*fields];
            for(int i=0;i<=rows;i++){
                const float h=levels.at(i);
                at[i]=hi(0.f,shell.enter(h,shell.root(h,impact)));
                if(i)at[i]=hi(at[i],at[i-1]);
            }
            nearsky::look(p,F(altitude),r.d,sun,r.pixel,time,at,all,rows);
            for(int to:{rows/2,rows*4/5,rows-1}){
                nearsky::look(p,F(altitude),r.d,sun,r.pixel,time,at,shorter,to);
                wrong+=std::memcmp(all,shorter,sizeof(F)*fields*(to+1))!=0;
                ++checked;
            }
        }
    }
    std::printf("%d of %d cloud prefixes changed\n",wrong,checked);
    return wrong||!checked;
}
