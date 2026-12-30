#pragma once
#include "ship-size.hpp"
#include "habitat-drydock.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
// Ships of a few pixels or less (ship-size.hpp). One ray a pixel cannot meet their parts, and thousands of kilometres away their places are rounded to half a metre.
// So the hull is drawn once by the hull's own code, from two kilometres and as large as it needs, and every pixel of the picture takes the exact mean of the piece it covers.
// The rays are fixed to the ship: it may stand anywhere between the pixels, its light stays the same. Needs Bounds and project() of scene.cpp.
namespace peri::ships {
struct Portrait {
    static constexpr double half=hull*1.1;                                          // metres of it to each side
    // Rays on an edge: 64 for a ship of up to 12 pixels, then two to a pixel, so that edges and lamps of a larger one are means as well.
    static int raysFor(double radius){return std::clamp(int(std::ceil(4.4*radius/32))*32,64,192);}
    const int side;const double cell;
    struct Sum {double v[4];};                                                      // red, green, blue as light; covered cells. Summed from the corner
    std::vector<Sum> sum;
    const Sum& at(int x,int y)const{return sum[size_t(y*(side+1)+x)];}
    Portrait(const Camera& c,const Ship& s,double x,double y,double z,double units,int rays):side(rays),cell(2*half/rays){
        struct Drawing {bool was=portrait;Drawing(){portrait=true;}~Drawing(){portrait=was;}} drawing;
        const double near=std::min(2000.,units*.9e6);                                // metres: from where
        Camera q=c;q.w=q.h=side;q.tanHalf=float(half/near);q.count=1;
        const Vec f{float(x/units),float(y/units),float(z/units)};
        const auto dot3=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        const auto part=[](Vec a,Vec b,float k){return Vec{a.x-b.x*k,a.y-b.y*k,a.z-b.z*k};};
        const auto unit=[&](Vec a){const float n=1/std::sqrt(dot3(a,a));return Vec{a.x*n,a.y*n,a.z*n};};
        q.forward=f;q.right=unit(part(c.right,f,dot3(c.right,f)));Vec u=part(c.up,f,dot3(c.up,f));u=part(u,q.right,dot3(u,q.right));q.up=unit(u);
        const double k=near*1.e-6/units;                                            // the eye goes to the ship, so planet light and shadow are those at its place
        q.pos=Vec{float(c.pos.x+x*(1-k)),float(c.pos.y+y*(1-k)),float(c.pos.z+z*(1-k))};
        q.ships[0]=s;q.ships[0].id|=0x40000000;q.ships[0].pos=Vec{float(x*k),float(y*k),float(z*k)};
        std::unique_ptr<yard::Exposure> own;
        {struct Alone {bool was=yard::Exposure::alone;Alone(){yard::Exposure::alone=true;}~Alone(){yard::Exposure::alone=was;}} only;
         own=std::make_unique<yard::Exposure>(q,true,colonies::Aperture{0,side,0,side});}
        constexpr int many=int(sizeof(F)/sizeof(float));const float step=q.tanHalf/side;
        std::vector<std::array<float,4>> cellOf(size_t(side*side));
        const V fv(q.forward),rv(q.right),uv(q.up);
        for(int j=0;j<side;j++)for(int i=0;i<side;i+=many){
            float a[many];for(int n=0;n<many;n++)a[n]=(2*(i+n)+1-side)*step;F across;std::memcpy(&across,a,sizeof a);
            V d=fv+uv*F((side-1-2*j)*step)+rv*across;const F length=1/sqrtF(dot(d,d));d=d*length;
            V color(0);F depth=1;own->draw(i,j,d,2*step*length,color,depth);
            const V light(lo(1.f,color.x*color.x),lo(1.f,color.y*color.y),lo(1.f,color.z*color.z));      // no lamp brighter than white, as the picture shows it: otherwise its light would hang on how it falls between the pixels
            const F hit=sel(depth<1,F(1),F(0));
            float o[4][many];std::memcpy(o[0],&light.x,sizeof o[0]);std::memcpy(o[1],&light.y,sizeof o[1]);std::memcpy(o[2],&light.z,sizeof o[2]);std::memcpy(o[3],&hit,sizeof o[3]);
            for(int n=0;n<many&&i+n<side;n++)for(int k_=0;k_<4;k_++)cellOf[size_t(j*side+i+n)][size_t(k_)]=o[3][n]>0?o[k_][n]:0.f;
        }
        sum.assign(size_t((side+1)*(side+1)),Sum{{0,0,0,0}});
        for(int j=0;j<side;j++){double row[4]={0,0,0,0};for(int i=0;i<side;i++)for(int k_=0;k_<4;k_++){row[k_]+=cellOf[size_t(j*side+i)][size_t(k_)];sum[size_t((j+1)*(side+1)+i+1)].v[k_]=at(i+1,j).v[k_]+row[k_];}}
    }
    // Everything left of and above a point, in cells.
    std::array<double,4> until(double x,double y)const{
        x=std::clamp(x,0.,double(side));y=std::clamp(y,0.,double(side));const int i=std::min(side-1,int(x)),j=std::min(side-1,int(y));const double a=x-i,b=y-j;std::array<double,4> r;
        for(int k=0;k<4;k++)r[size_t(k)]=(at(i,j).v[k]*(1-a)+at(i+1,j).v[k]*a)*(1-b)+(at(i,j+1).v[k]*(1-a)+at(i+1,j+1).v[k]*a)*b;
        return r;
    }
};
// The threads of one picture share a ship's small picture: each takes one that nobody has begun, and waits only for what is left.
struct Shared {
    std::array<double,29> key;std::atomic<bool> taken{false};momentshared::Team once;std::unique_ptr<Portrait> picture;
    explicit Shared(const std::array<double,29>& k):key(k){}
    void make(const Camera& c,const Ship& s,double x,double y,double z,double units,int rays){yard::Hands::make(once,[&]{picture=std::make_unique<Portrait>(c,s,x,y,z,units,rays);});}
    static std::shared_ptr<Shared> get(const Camera& c,const Ship& s,double x,double y,double z,int rays){
        const std::array<double,29> k{double(rays),x,y,z,s.forward.x,s.forward.y,s.forward.z,s.up.x,s.up.y,s.up.z,double(s.id),c.pos.x,c.pos.y,c.pos.z,c.forward.x,c.forward.y,c.forward.z,c.right.x,c.right.y,c.right.z,
            c.up.x,c.up.y,c.up.z,double(c.nearBody),c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime(),double(::ephemeris::body())};
        static std::mutex lock;static std::array<std::shared_ptr<Shared>,64> kept;static unsigned next=0;
        std::shared_ptr<Shared> old;std::lock_guard<std::mutex> hold(lock);
        for(const auto& q:kept)if(q&&q->key==k)return q;
        auto& slot=kept[next++%kept.size()];old=std::move(slot);slot=std::make_shared<Shared>(k);return slot;
    }
};
struct Points {
    struct Point {Bounds box;std::shared_ptr<Shared> picture;const Ship* ship;double x,y,z,units;double px,py,cells;float before,weight;int rays;};      // middle in pixels, cells a pixel
    std::vector<Point> all;int count=0;
    template<class Here> void prepare(const Camera& c,Here){
        count=0;all.clear();if(!byPixel()||c.nearBody==-2)return;
        const auto window=colonies::workerFrame.cover(c.w,c.h);
        for(int i=0;i<c.count;i++){
            const Ship& s=c.ships[i];if(onFoot(s))continue;
            const bool offset=(s.id&0x40000000)!=0;
            const double x=offset?s.pos.x:double(s.pos.x)-c.pos.x,y=offset?s.pos.y:double(s.pos.y)-c.pos.y,z=offset?s.pos.z:double(s.pos.z)-c.pos.z;
            const double units=std::sqrt(x*x+y*y+z*z),away=units*1.e6;if(!(away>20*hull))continue;
            const float weight=1-screen::share(screen::radius(c,hull,away),from,full);if(weight<=0||!placed(c,s,away))continue;       // the rest is the hull's
            const double ahead=x*c.forward.x+y*c.forward.y+z*c.forward.z;if(ahead<=.2*units)continue;
            const double one=ahead*1.e6*2.*c.tanHalf/c.h;                                    // metres a pixel at its place
            if(45./(one*one)<1.e-6)continue;                                                 // some 45 square metres of outline: less than a thousandth of white, even in full light
            const double px=.5*c.w-.5+(x*c.right.x+y*c.right.y+z*c.right.z)*1.e6/one,py=.5*c.h-.5-(x*c.up.x+y*c.up.y+z*c.up.z)*1.e6/one,reach=Portrait::half/one+1;
            Bounds box{i,int(std::floor(std::max(-16.,px-reach))),int(std::ceil(std::min(c.w+16.,px+reach)))+1,int(std::floor(std::max(-16.,py-reach))),int(std::ceil(std::min(c.h+16.,py+reach)))+1,0.f};
            int l=box.x0,r=box.x1-1,t=box.y0,b=box.y1-1;if(l>r||t>b||!window.limit(l,r,t,b))continue;     // not in this strip
            const int rays=Portrait::raysFor(screen::radius(c,hull,away));all.push_back({box,Shared::get(c,s,x,y,z,rays),&s,x,y,z,units,px,py,one*rays/(2*Portrait::half),float(units-2*hull*1.e-6),weight,rays});
        }
        for(auto& p:all)if(!p.picture->taken.exchange(true))p.picture->make(c,*p.ship,p.x,p.y,p.z,p.units,p.rays);
        for(auto& p:all)p.picture->make(c,*p.ship,p.x,p.y,p.z,p.units,p.rays);
        std::sort(all.begin(),all.end(),[](const Point& a,const Point& b){return a.before>b.before;});count=int(all.size());   // the farthest first
    }
    void draw(int x,int y,V,V& color,F& depth)const{
        constexpr int many=int(sizeof(F)/sizeof(float));
        for(const auto& p:all){
            if(!p.box.row(y)||!p.box.packet(x))continue;
            alignas(64) float o[4][many];bool some=false;const double mid=.5*p.rays,per=1/(p.cells*p.cells),y0=mid+(y-.5-p.py)*p.cells,y1=y0+p.cells;
            for(int n=0;n<many;n++){
                const double x0=mid+(x+n-.5-p.px)*p.cells,x1=x0+p.cells;for(auto& q:o)q[n]=0;
                if(x1<=0||x0>=p.rays||y1<=0||y0>=p.rays)continue;
                const Portrait& own=*p.picture->picture;const auto a=own.until(x0,y0),b=own.until(x1,y0),c=own.until(x0,y1),d=own.until(x1,y1);
                for(int k=0;k<4;k++)o[k][n]=float(std::max(0.,(d[size_t(k)]-b[size_t(k)]-c[size_t(k)]+a[size_t(k)])*per)*p.weight);
                some=some||o[3][n]>0;
            }
            if(!some)continue;
            F r,g,b,share;std::memcpy(&r,o[0],sizeof r);std::memcpy(&g,o[1],sizeof g);std::memcpy(&b,o[2],sizeof b);std::memcpy(&share,o[3],sizeof share);
            const auto open=(share>0)&(F(p.before)<depth);if(!any(open))continue;
            const V square=color*color*(1-lo(1.f,share))+V(r,g,b);
            color=sel(open,V(sqrtF(square.x),sqrtF(square.y),sqrtF(square.z)),color);depth=sel(open&(share>.5f),F(p.before),depth);
        }
    }
};
}
