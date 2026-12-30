#pragma once
// far-land.hpp   LIGHT FROM THE LAND ACROSS: the sunlit floor and far wall of a crater or gorge light the city in the shade. Nothing is added by hand.
// A ray thrown back from a wall that leaves the city asks here: how much sunlight does the land over there send back this way?
//   FarLand far; far.build(x0,z0,x1,z1,400, height, stands, y0,y1, near, nearHeight);  once. height(x,z): true ground far out. stands(y): z of the slope at height y. nearHeight(x,z): ground close by, up to `near` metres
//   double k=far.light(o,d,sun);   share of that sun's beam that comes from direction d (0: black sky, near ground, or land in the shade)
// The land is coarse on purpose (one value per cell, soft between directions): it is only for light that is thrown back, never for what the eye sees.
// Close ground gives nothing (an error towards dark, never towards light). The city is taken as one column in x: right while the land across is much farther away than the city is wide.
#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>
struct FarLand {
    double albedo=.24;
    template<class A,class B,class C> void build(double x0,double z0,double x1,double z1,double cell,A height,B stands,double y0,double y1,double near,C nearHeight){
        x0_=x0;z0_=z0;cell_=cell;n=int((x1-x0)/cell)+1;m=int((z1-z0)/cell)+1;h.resize(size_t(n)*m);top=-1e9;for(int k=0;k<m;++k)for(int i=0;i<n;++i){const float v=float(height(x0+i*cell,z0+k*cell));h[size_t(k)*n+size_t(i)]=v;top=std::max(top,double(v));}
        low_=y0;high_=std::max(y0+1,y1);hit.assign(size_t(H)*A_*E_,-1);
        for(int c=0;c<H;++c){const double y=low_+(high_-low_)*c/(H-1)+4,z=stands(y-4)+4;for(int a=0;a<A_;++a)for(int e=0;e<E_;++e){const double w=2*M_PI*a/A_-M_PI,rise=T0+(T1-T0)*e/(E_-1),dx=std::sin(w),dz=std::cos(w);bool shut=false;
            for(double s=30;s<near&&!shut;s+=s<300?15:40)shut=nearHeight(dx*s,z+dz*s)>y+rise*s;if(shut)continue;
            for(double s=near;s<60000;s+=cell_/2){const double x=dx*s,q=z+dz*s;if(x<x0_||q<z0_||x>x0_+(n-1)*cell_||q>z0_+(m-1)*cell_)break;const double g=y+rise*s;if(rise>=0&&g>top)break;if(ground(x,q)>g){hit[at(c,a,e)]=int(std::lround((q-z0_)/cell_))*n+int(std::lround((x-x0_)/cell_));break;}}}}
        const std::lock_guard<std::mutex> hold(lock);all.clear();static std::atomic<unsigned long long> number{0};id=++number;}
    double light(double ox,double oy,double oz,double dx,double dy,double dz,double sx,double sy,double sz)const{
        (void)ox;(void)oz;const double flat=std::hypot(dx,dz);if(hit.empty()||flat<.05)return 0;const double rise=dy/flat;if(rise<=T0||rise>=T1)return 0;const Sun* q=sun(sx,sy,sz);if(!q->any)return 0;
        const double a=(std::atan2(dx,dz)+M_PI)/(2*M_PI)*A_,e=(rise-T0)/(T1-T0)*(E_-1),c=std::clamp((oy-low_)/(high_-low_),0.,1.)*(H-1);const int i=int(a),j=std::min(E_-2,int(e)),k=std::min(H-2,int(c));const double u=a-i,v=e-j,w=c-k;
        const auto g=[&](int kk,int ii,int jj){return double(q->give[at(k+kk,(i+ii)%A_,j+jj)]);};const auto f=[&](int kk){return (g(kk,0,0)*(1-u)+g(kk,1,0)*u)*(1-v)+(g(kk,0,1)*(1-u)+g(kk,1,1)*u)*v;};return f(0)*(1-w)+f(1)*w;}
private:
    static constexpr int H=6,A_=72,E_=40;static constexpr double T0=-1.1,T1=.35;struct Sun {double x,y,z;bool any=false;std::vector<float> give;};
    static size_t at(int c,int a,int e){return (size_t(c)*A_+size_t(a))*E_+size_t(e);}
    double x0_=0,z0_=0,cell_=400,top=0,low_=0,high_=1;int n=0,m=0;std::vector<float> h;std::vector<int> hit;unsigned long long id=0;mutable std::mutex lock;mutable std::vector<std::shared_ptr<const Sun>> all;
    double ground(double x,double z)const{const double u=std::clamp((x-x0_)/cell_,0.,n-1.001),v=std::clamp((z-z0_)/cell_,0.,m-1.001);const int i=int(u),k=int(v);const double a=u-i,b=v-k;const float* q=h.data()+size_t(k)*n+size_t(i);return (q[0]*(1-a)+q[1]*a)*(1-b)+(q[n]*(1-a)+q[n+1]*a)*b;}
    const Sun* sun(double x,double y,double z)const{struct Mine {unsigned long long id=0;std::shared_ptr<const Sun> q;};static thread_local Mine mine[4];static thread_local unsigned turn=0;for(const Mine& w:mine)if(w.id==id&&w.q->x==x&&w.q->y==y&&w.q->z==z)return w.q.get();Mine& w=mine[turn++&3];w.q=make(x,y,z);w.id=id;return w.q.get();}
    std::shared_ptr<const Sun> make(double x,double y,double z)const{const std::lock_guard<std::mutex> hold(lock);for(const auto& q:all)if(q->x==x&&q->y==y&&q->z==z)return q;auto q=std::make_shared<Sun>();q->x=x;q->y=y;q->z=z;q->give.assign(hit.size(),0);
        const double flat=std::hypot(x,z);if(y>0&&flat>1e-6){std::vector<float> lit(h.size(),-1);const double ux=x/flat,uz=z/flat,rise=y/flat;
            for(size_t k=0;k<hit.size();++k){const int c=hit[k];if(c<0)continue;float& v=lit[size_t(c)];if(v<0){const double px=x0_+(c%n)*cell_,pz=z0_+(c/n)*cell_,g=h[size_t(c)],nx=-(ground(px+cell_,pz)-ground(px-cell_,pz))/(2*cell_),nz=-(ground(px,pz+cell_)-ground(px,pz-cell_))/(2*cell_),l=std::sqrt(nx*nx+1+nz*nz),lean=(nx*x+y+nz*z)/l;double open=1;if(lean>0)for(double s=cell_*1.5;g+rise*s<top&&open>0;s+=cell_*.75)open=std::min(open,std::clamp(.5+(g+rise*s-ground(px+ux*s,pz+uz*s))/(.03*s+30),0.,1.));v=float(albedo*std::max(0.,lean)*open);}
                q->give[k]=v;q->any|=v>0;}}
        if(all.size()>=16)all.erase(all.begin());all.push_back(q);return q;}
};
