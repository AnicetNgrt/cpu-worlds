// The water round a town as it is now, asked of the renderer's own land. Compiled from the scene's headers, no copy of any rule.
//   water PLACE.txt BODY OUT <GRIDS     one grid a line: x0 z0 metres between two points, how many along x, along z
// OUT: five float32 for each point, x fastest: height of the ground or the water's surface, height of the bed under it, kind, and the way the water runs along x and z in metres a second.
// Heights in metres in the town's own frame. Kind: 0 dry, 1 sea, 2 still water, 3 running water.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "core.h"
#include "terrain.hpp"
int main(int n,char** a){
    if(n!=4){std::fprintf(stderr,"water PLACE.txt BODY OUT <GRIDS\n");return 2;}
    const int body=std::atoi(a[2]);constexpr double R[5]={10e6,16e6,1.42e6,14e6,11e6};double o[3],e[3],u[3],N[3];bool framed=false;
    {std::ifstream f(a[1]);std::string line,k;while(std::getline(f,line)){std::istringstream s(line);s>>k;if(k=="origin")s>>o[0]>>o[1]>>o[2];if(k=="axes"){for(double* p:{e,u,N})s>>p[0]>>p[1]>>p[2];framed=true;break;}}}
    if(!framed){std::fprintf(stderr,"no axes in %s\n",a[1]);return 1;}
    struct Grid {double x0,z0,cell;int nx,nz;size_t at;};std::vector<Grid> grid;size_t many=0;Grid g;
    while(std::scanf("%lf %lf %lf %d %d",&g.x0,&g.z0,&g.cell,&g.nx,&g.nz)==5){g.at=many;many+=size_t(g.nx)*size_t(g.nz);grid.push_back(g);}
    std::vector<float> out(many*5);struct Row {int g,j;};std::vector<Row> rows;for(int k=0;k<int(grid.size());++k)for(int j=0;j<grid[size_t(k)].nz;++j)rows.push_back({k,j});
    const auto ask=[&](double x,double z,float* q){
        static thread_local const auto f=std::make_unique<peri::geo::Frame>();double y=-(x*x+z*z)/(2*R[body]),up=1;      // every point from the same first guess: the threads leave no trace
        for(int k=0;k<6;++k){double p[3],l=0;up=0;for(int i=0;i<3;++i){p[i]=o[i]+e[i]*x+u[i]*y+N[i]*z;l+=p[i]*p[i];}l=std::sqrt(l);for(int i=0;i<3;++i)up+=p[i]/l*u[i];f->init(body,p[0]*1e-6,p[1]*1e-6,p[2]*1e-6);const double d=(R[body]+f->scalarHeight*1e6-l)/up;y+=d;if(std::abs(d)<.001)break;}
        const auto along=[&](const double* w){return f->riverCourse.x*w[0]+f->riverCourse.y*w[1]+f->riverCourse.z*w[2];};
        const double over=f->scalarHeight*1e6-7790,running=std::hypot(along(e),along(N)),still=std::max(0.,-double(f->bedOffset)),part=std::clamp((double(f->riverWet)-.9)*10,0.,1.),stream=f->riverDepth+f->trunkImmersion/std::max(.5f,f->riverWet),deep=still+part*std::max(0.,stream-still);      // as WaterStation, water-contact.hpp
        q[0]=float(y);q[1]=float(y-deep/up);q[2]=deep<.02?0:body==0&&over<.002?1:running>.05?3:2;q[3]=float(along(e));q[4]=float(along(N));};
    std::atomic<size_t> next{0};std::vector<std::thread> all;for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)all.emplace_back([&]{for(size_t r;(r=next++)<rows.size();){const Grid& q=grid[size_t(rows[r].g)];for(int i=0;i<q.nx;++i)ask(q.x0+i*q.cell,q.z0+rows[r].j*q.cell,&out[(q.at+size_t(rows[r].j)*size_t(q.nx)+size_t(i))*5]);}});for(auto& t:all)t.join();
    std::FILE* f=std::fopen(a[3],"wb");if(!f)return 1;std::fwrite(out.data(),4,out.size(),f);return std::fclose(f)?1:0;
}
