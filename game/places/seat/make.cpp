// Writes the seat of a town: the ground round it as it is now, in the town's own frame, contracts/town-seat.md.
//   make OUT.seat NAME KIND BODY PLACE.txt FROM <GRIDS     one grid a line, the finest first: x0 z0 metres between two heights, how many along x, along z
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
namespace civcity {double landHeight(int body,double x,double y,double z),landFloor(int body,double x,double y,double z);}      // a town at the shore builds on the floor of the sea, the others on what they see
int main(int n,char** a){
    if(n!=7){std::fprintf(stderr,"make OUT.seat NAME KIND BODY PLACE.txt FROM <GRIDS\n");return 2;}
    const int body=std::atoi(a[4]);const auto land=std::string(a[3])=="shore"?civcity::landFloor:civcity::landHeight;constexpr double R[5]={10e6,16e6,1.42e6,14e6,11e6};double o[3],e[3],u[3],N[3];std::string origin,axes;
    {std::ifstream f(a[5]);std::string line,k;while(std::getline(f,line)){std::istringstream s(line);s>>k;if(k=="origin"){origin=line.substr(0,line.rfind(' '));s>>o[0]>>o[1]>>o[2];}if(k=="axes"){axes=line;for(double* p:{e,u,N})s>>p[0]>>p[1]>>p[2];break;}}if(axes.empty()){std::fprintf(stderr,"no axes in %s\n",a[5]);return 1;}}
    // The point of the ground over (x, z) of the frame, by its own radius; to the millimetre.
    const auto height=[&](double x,double z,double y){for(int k=0;k<6;++k){double p[3],l=0,up=0;for(int i=0;i<3;++i){p[i]=o[i]+e[i]*x+u[i]*y+N[i]*z;l+=p[i]*p[i];}l=std::sqrt(l);for(int i=0;i<3;++i)up+=p[i]/l*u[i];const double d=(R[body]+land(body,p[0],p[1],p[2])-l)/up;y+=d;if(std::abs(d)<.001)break;}return y;};
    std::vector<std::int32_t> grid,ground;
    struct Row {size_t at;int g,j;};std::vector<Row> rows;double x0,z0,cell;int nx,nz;
    while(std::scanf("%lf %lf %lf %d %d",&x0,&z0,&cell,&nx,&nz)==5){for(double v:{x0,z0,cell})grid.push_back(std::int32_t(std::lround(v*100)));for(int v:{nx,nz,0,1})grid.push_back(v);for(int j=0;j<nz;++j)rows.push_back({ground.size()+size_t(j)*nx,int(grid.size()/7)-1,j});ground.resize(ground.size()+size_t(nx)*nz);}
    std::atomic<size_t> next{0};std::vector<std::thread> all;for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)all.emplace_back([&]{for(size_t r;(r=next++)<rows.size();){
        const auto* g=&grid[size_t(rows[r].g)*7];for(int i=0;i<g[3];++i){const double x=(g[0]+double(i)*g[2])*.01,z=(g[1]+double(rows[r].j)*g[2])*.01;ground[rows[r].at+i]=std::int32_t(std::lround(100*height(x,z,-(x*x+z*z)/(2*R[body]))));}}});for(auto& t:all)t.join();      // every height from the same first guess: the threads leave no trace
    // Two bytes a height: whole steps over the lowest height of its grid, 1 cm where the grid spans less than 655 m.
    std::vector<std::uint16_t> packed(ground.size());size_t from=0;
    for(size_t g=0;g<grid.size();g+=7){const size_t to=from+size_t(grid[g+3])*size_t(grid[g+4]);const auto [low,high]=std::minmax_element(ground.begin()+long(from),ground.begin()+long(to));const int base=*low,step=(*high-base)/65535+1;grid[g+5]=base;grid[g+6]=step;for(size_t i=from;i<to;++i)packed[i]=std::uint16_t((ground[i]-base+step/2)/step);from=to;}
    std::FILE* f=std::fopen(a[1],"wb");if(!f)return 1;
    std::fprintf(f,"seat 1\ntown %s %s %d\n%s\n%s\nfrom %s\nmoved 0 0 0 0\ntable grid i32 7 %zu 0\ntable ground u16 1 %zu %zu\nend\n",a[2],a[3],body,origin.c_str(),axes.c_str(),a[6],grid.size()/7,packed.size(),grid.size()*4);
    std::fwrite(grid.data(),4,grid.size(),f);std::fwrite(packed.data(),2,packed.size(),f);return std::fclose(f)?1:0;
}
