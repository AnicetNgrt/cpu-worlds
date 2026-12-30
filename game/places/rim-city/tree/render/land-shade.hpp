#pragma once
// land-shade.hpp   SHADE OF THE LAND, for every city in a crater, a gorge or a fjord.
// Question: is the sun behind the land, seen from here? Then no ray has to go through the city to find out that this point gets no sun.
// It answers "yes" only where that is certain; everywhere else it says "no", which means: ask the ray, as before. It never makes a lit point dark.
//
//   LandShade shade;                                                   one for each city, kept as long as the city
//   shade.build(x0,z0,x1,z1,40,[&](double x,double z){return height;});   once, in the city's own axes (y up); the true ground, sampled every cell/2
//   if(shade.hidden(o.x,o.y,o.z,d.x,d.y,d.z)) ...the sun in direction d (unit, upwards) is behind the land...
//
// Any number of threads may ask at once. A table is made for each .02 of sun direction (about 5 ms) and the last 24 are kept.
// Why "yes" is certain: a hill counts with its LOWEST height within one cell all round, minus `slack` for what lies between the samples;
// the hill must reach across every direction that shares the table; the sun is taken at its highest within the table; the way to the hill at its longest.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>
struct LandShade {
    double slack=3;
    template<class Height> void build(double x0,double z0,double x1,double z1,double cell,Height height){
        x0_=x0;z0_=z0;cell_=cell;n=int((x1-x0)/cell)+1;m=int((z1-z0)/cell)+1;const int a=2*n-1,b=2*m-1;std::vector<float> s(size_t(a)*b);for(int k=0;k<b;++k)for(int i=0;i<a;++i)s[size_t(k)*a+size_t(i)]=float(height(x0+i*cell/2,z0+k*cell/2));
        low.assign(size_t(n)*m,0);top=-1e9;for(int k=0;k<m;++k)for(int i=0;i<n;++i){float v=1e30f;for(int q=-2;q<=2;++q)for(int p=-2;p<=2;++p)v=std::min(v,s[size_t(std::clamp(2*k+q,0,b-1))*a+size_t(std::clamp(2*i+p,0,a-1))]);low[size_t(k)*n+size_t(i)]=v;top=std::max(top,double(v));}
        const std::lock_guard<std::mutex> hold(lock);tables.clear();static std::atomic<unsigned long long> number{0};id=++number;}
    bool hidden(double ox,double oy,double oz,double dx,double dy,double dz)const{
        if(low.empty()||dy<=0||oy>=top)return false;const double u=(ox-x0_)/cell_,v=(oz-z0_)/cell_;if(!(u>=0&&v>=0&&u<n-1&&v<m-1))return false;
        const long long kx=std::llround(dx/step),kz=std::llround(dz/step);struct Mine {unsigned long long id=0;long long kx=0,kz=0;std::shared_ptr<const Table> q;};static thread_local Mine mine[4];static thread_local unsigned turn=0;const Table* q=nullptr;
        for(const Mine& w:mine)if(w.id==id&&w.kx==kx&&w.kz==kz)q=w.q.get();if(!q){Mine& w=mine[turn++&3];w.q=table(kx,kz);w.id=id;w.kx=kx;w.kz=kz;q=w.q.get();}
        const float* a=q->shade.data()+size_t(v)*n+size_t(u);return oy<std::min({a[0],a[1],a[n],a[n+1]});}
private:
    static constexpr double step=.02;struct Table {long long kx,kz;std::vector<float> shade;};
    double x0_=0,z0_=0,cell_=40,top=0;int n=0,m=0;unsigned long long id=0;std::vector<float> low;mutable std::mutex lock;mutable std::vector<std::shared_ptr<const Table>> tables;
    std::shared_ptr<const Table> table(long long kx,long long kz)const{
        const std::lock_guard<std::mutex> hold(lock);for(const auto& q:tables)if(q->kx==kx&&q->kz==kz)return q;auto q=std::make_shared<Table>();q->kx=kx;q->kz=kz;q->shade.assign(low.size(),-1e9f);
        const double x=kx*step,z=kz*step,w=std::hypot(x,z),off=step*.7072;       // the table's middle; no direction in it is farther away than off
        if(w>4*off&&w-off<.9995){
            const double flat=w-off,rise=std::sqrt(std::max(0.,1-flat*flat))/flat,side=off/flat,ux=x/w,uz=z/w;       // the steepest sun of the table and its widest turn to the side
            for(int k=0;k<m;++k)for(int i=0;i<n;++i){double best=-1e9;const double here=low[size_t(k)*n+size_t(i)];
                for(double s=2*cell_;top-rise*s>std::max(best,here-200);s+=cell_){const double g=s*side+cell_/2;const int j=int(std::ceil(g/cell_));double least=1e30;
                    for(int e=-j;e<=j;++e){const double a=i+(ux*s-uz*g*e/j)/cell_,c=k+(uz*s+ux*g*e/j)/cell_;const int p=int(std::lround(a)),r=int(std::lround(c));if(p<0||r<0||p>=n||r>=m){least=-1e30;break;}least=std::min(least,double(low[size_t(r)*n+size_t(p)]));}
                    if(least<-1e29)break;best=std::max(best,least-rise*(s+1.5*cell_));}
                q->shade[size_t(k)*n+size_t(i)]=float(best-slack);}}
        if(tables.size()>=24)tables.erase(tables.begin());tables.push_back(q);return q;}
};
