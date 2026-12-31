#pragma once
// The seat of a town, contracts/town-seat.md: the ground it was built on, from a file, never from the land of the moment. So the town, its walls, its floors and its people cannot part when the land changes.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>
namespace seat {
struct Grid {double x0,z0,cell;int nx,nz;double base,step;std::vector<std::uint16_t> y;};      // metres in the town's flat frame: base + step * y, x fastest
struct File {
    double o[3]{},e[3]{},u[3]{},n[3]{},radius=0;int body=-1;std::vector<Grid> ground;      // the finest first
    static constexpr double Tile=64;std::unordered_map<std::int64_t,int> tile;static std::int64_t key(double x,double z){return (std::int64_t(std::floor(x/Tile))<<32)^std::int64_t(std::uint32_t(std::int32_t(std::floor(z/Tile))));}      // the fine squares, each of one Tile, by their place
    explicit File(const char* name){
        std::FILE* f=std::fopen(name,"rb");char line[512],word[64];if(!f||!std::fgets(line,sizeof line,f)||std::string(line)!="seat 1\n")stop(name);
        struct Table {std::string name;long rows,at;};std::vector<Table> t;
        while(std::fgets(line,sizeof line,f)&&std::string(line)!="end\n"){
            if(std::sscanf(line,"%63s",word)!=1)continue;const std::string k=word;
            if(k=="town")std::sscanf(line,"%*s %*s %*s %d",&body);
            else if(k=="origin")std::sscanf(line,"%*s %lf %lf %lf",o,o+1,o+2);
            else if(k=="axes")std::sscanf(line,"%*s %lf %lf %lf %lf %lf %lf %lf %lf %lf",e,e+1,e+2,u,u+1,u+2,n,n+1,n+2);
            else if(k=="table"){char type[16];int columns;long rows,at;if(std::sscanf(line,"%*s %63s %15s %d %ld %ld",word,type,&columns,&rows,&at)!=5)stop(name);t.push_back({word,rows,at});}
        }
        const long base=std::ftell(f);constexpr double R[5]={10e6,16e6,1.42e6,14e6,11e6};if(body<0||body>4)stop(name);radius=R[body];
        const auto find=[&](const char* n)->const Table&{for(const Table& q:t)if(q.name==n)return q;stop(name);};
        const Table& g=find("grid");std::vector<std::int32_t> row(size_t(g.rows)*7);std::fseek(f,base+g.at,SEEK_SET);if(std::fread(row.data(),28,size_t(g.rows),f)!=size_t(g.rows))stop(name);
        std::fseek(f,base+find("ground").at,SEEK_SET);
        for(long i=0;i<g.rows;++i){const std::int32_t* r=&row[size_t(i)*7];Grid q{r[0]*.01,r[1]*.01,r[2]*.01,r[3],r[4],r[5]*.01,r[6]*.01,{}};q.y.resize(size_t(q.nx)*size_t(q.nz));if(std::fread(q.y.data(),2,q.y.size(),f)!=q.y.size())stop(name);ground.push_back(std::move(q));}
        std::fclose(f);for(size_t i=0;i<ground.size();++i){const Grid& q=ground[i];if(std::lround((q.nx-1)*q.cell)==long(Tile)&&q.nx==q.nz)tile.emplace(key(q.x0,q.z0),int(i));}
    }
    [[noreturn]] static void stop(const char* name){std::fprintf(stderr,"seat: %s is not a seat file\n",name);std::exit(9);}
    // Height of the ground in the town's frame, from the finest grid that knows the place; the edge of the widest one goes on outside it.
    // calm: without the fine squares, for the plan of a town, which must not hang on every stone.
    double at(double x,double z,bool calm=false)const{
#ifdef SEAT_ASKED      // the program that makes the seat wants to know where a town asks
        if(!calm)SEAT_ASKED(x,z);
#endif
        const Grid* g=&ground.back();if(const auto it=calm?tile.end():tile.find(key(x,z));it!=tile.end())g=&ground[size_t(it->second)];else for(size_t i=tile.size();i<ground.size();++i)if(const Grid& q=ground[i];x>=q.x0&&z>=q.z0&&x<=q.x0+(q.nx-1)*q.cell&&z<=q.z0+(q.nz-1)*q.cell){g=&q;break;}
        const double a=std::clamp((x-g->x0)/g->cell,0.,g->nx-1.0001),b=std::clamp((z-g->z0)/g->cell,0.,g->nz-1.0001);const int i=int(a),j=int(b);const double s=a-i,t=b-j;const std::uint16_t* p=&g->y[size_t(j)*size_t(g->nx)+size_t(i)];
        return ((p[0]*(1-s)+p[1]*s)*(1-t)+(p[g->nx]*(1-s)+p[g->nx+1]*s)*t)*g->step+g->base;}
    // The same as metres over the radius of the body above a point given from its centre, any length: what the renderer's own land answers.
    double over(double x,double y,double z,bool calm=false)const{
        const double l=std::sqrt(x*x+y*y+z*z),d[3]={x/l,y/l,z/l};const auto dot=[](const double* a,const double* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        const double de=dot(d,e),du=dot(d,u),dn=dot(d,n),oe=dot(o,e),ou=dot(o,u),on=dot(o,n);double t=ou/std::max(.1,du);for(int k=0;k<4;++k)t=(at(t*de-oe,t*dn-on,calm)+ou)/du;return t-radius;}
};
// The seat of the place that asks; each place has settings of its own.
inline const File& file(){static const File f=[]{const char* n=std::getenv("PERI_CIV_SEAT");if(!n){std::fprintf(stderr,"seat: PERI_CIV_SEAT is not set\n");std::exit(9);}return File(n);}();return f;}
}
