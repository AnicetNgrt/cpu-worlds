#pragma once
#include "fields.hpp"
#include "city-shore.hpp"
#include "metro.hpp"
#include <cstdint>
#include <vector>
#include <algorithm>
#include <array>
#include <cmath>

// Static boundary conditions for the live ocean solve. The horizon sees
// the same developed parcels and pier cross-sections as the ray tracer.
// Long-wave energy advects over a subcell wet mask. The wall return uses
// the actual contact curves, even when a pier is smaller than one cell.
namespace peri::metropolis::tide {
using plan::Point;
struct Tide {
    // Incoming intensity averaged over angle, first horizontal moment,
    // and nearest edges. Prefilter energy rather than wave amplitude.
    static constexpr int N=1536;
    static constexpr double dx=44.;
    static constexpr int sub=4;
    static constexpr float width=24.f;
    struct Current {float mass=0.f,x=0.f,z=0.f;};
    struct Edge {float x,z,ux,uz,length,rho;};
    std::vector<Current> flow;
    struct Index {unsigned begin=0,end=0;};
    std::vector<Index> ids;
    std::vector<Edge> segments;
    std::vector<unsigned> address;
    static int cell(double u){return int(std::floor(u/dx+N*.5));}
    static bool valid(int i){return unsigned(i)<N;}
    static float range2(const Edge& e,float x,float z,float& sx,float& sz){
        x-=e.x;z-=e.z;
        float along=std::clamp(x*e.ux+z*e.uz,.0f,e.length);
        sx=x-along*e.ux;sz=z-along*e.uz;return sx*sx+sz*sz;
    }
    template<class Emit> void footprint(const Edge& e,Emit&& emit){
        float u=e.x+e.ux*e.length,v=e.z+e.uz*e.length;
        int x0=cell(std::min(e.x,u)-width),x1=cell(std::max(e.x,u)+width);
        int z0=cell(std::min(e.z,v)-width),z1=cell(std::max(e.z,v)+width);
        constexpr float radius=width+float(dx)*.708f;
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
            if(!valid(x)||!valid(z))continue;
            float a,b;
            if(range2(e,float((x+.5-N*.5)*dx),float((z+.5-N*.5)*dx),a,b)<radius*radius)emit(z*N+x);
        }
    }
    void edge(Point p,Point q,float rho){
        Point e=q-p;
        double l=e.length();
        if(l<1.e-6)return;
        segments.push_back({float(p.x),float(p.z),float(e.x/l),float(e.z/l),float(l),rho});
    }
    struct Mask {
        std::vector<uint16_t> bits;
        Mask():bits(N*N){}
        void face(Point a,Point b,Point c,Point d){
            auto at=[](Point p){return p*(double(sub)/dx)+Point{N*sub*.5,N*sub*.5};};
            Point polygon[]={at(a),at(b),at(c),at(d),at(a)};
            double bottom=polygon[0].z,top=bottom;
            for(auto p:polygon){bottom=std::min(bottom,p.z);top=std::max(top,p.z);}
            for(int y=std::max(0,int(std::ceil(bottom-.5)));y<N*sub&&y+.5<top;y++){
                double left=N*sub,right=-1.;
                for(int j=0;j<4;j++){
                    Point p=polygon[j],q=polygon[j+1];
                    if((p.z<=y+.5)==(q.z<=y+.5))continue;
                    double x=p.x+(q.x-p.x)*((y+.5-p.z)/(q.z-p.z));
                    left=std::min(left,x);right=std::max(right,x);
                }
                for(int x=std::max(0,int(std::ceil(left-.5)));x<N*sub&&x+.5<right;x++)
                    bits[(y/sub)*N+x/sub]|=uint16_t(1u<<((y%sub)*sub+x%sub));
            }
        }
        void fractional(Point p,double area){
            int x=cell(p.x),z=cell(p.z);if(!valid(x)||!valid(z))return;
            int k=std::clamp(int(std::lround(area*(sub*sub/(dx*dx)))),1,16);
            bits[z*N+x]|=uint16_t((1u<<k)-1u);
        }
    };
    void foundations(Mask& water){
        const auto& shore=land::foreshore(0);
        const auto& site=fabric(0);
        for(unsigned id=0;id<site.islands.size();id++){
            const auto& m=site.islands[id];
            // Hull toe and the independent landform occupy a union.
            const auto& bank=shore.banks[id];
            auto strip=[&](Point a,Point b,Point c,Point d,bool start,bool end,float material){
                water.face(a,b,c,d);
                if(start)edge(a,b,material);
                edge(b,c,material);edge(d,a,material);
                if(end)edge(c,d,material);
            };
            const double turn=m.turn();
            double at[]={-m.z+.8,-m.z+turn-.84,m.z-turn+.84,m.z-.8};
            auto side=[&](int i,int s){return m.world(s*m.limit(at[i],s,.84),at[i]);};
            for(int i=1;i<=3;i++)
                strip(side(i-1,-1),side(i-1,1),side(i,1),side(i,-1),i==1,i==3,.83f);
            if(!bank.count)continue;
            auto& base=shore.lots[shore.first[id]];
            auto arc=[&](int i,bool forward){
                auto& q=bank.edge[i];
                return Point{base.p.x,base.p.z}+m.e*(forward?q.right:-q.left)+m.e.right()*q.z;
            };
            for(int k=1;k<bank.count;k++)
                strip(arc(k-1,false),arc(k-1,true),arc(k,true),arc(k,false),k==1,k+1==bank.count,.54f);
        }
        // Pontoons cross the spherical water surface at different heights
        // along a graded viaduct. Use the curved section, not the bridge deck.
        const auto& roads=plan::routes(0).spans;
        for(unsigned i=0;i<roads.size();i++){
            auto& q=roads[i];auto h=civil::elevation(q,0,i);
            const auto ax=(q.b.p-q.a.p)*(1./q.distance);
            for(int j=1;j<h.count;j++){
                double u=double(j)/h.count;
                Point p=q.a.p+(q.b.p-q.a.p)*u;
                double surface=spindle::sea;
                double cut=std::sqrt(surface*surface-p.dot(p))-surface-h.low;
                double high=h.y0+u*(h.y1-h.y0)-h.low;
                if(cut<0||cut>=high)continue;
                double keel=std::min(9.,high*.42);
                double rx,rz;
                if(cut<keel){
                    double t=cut/keel;
                    double r=std::sqrt(.73*.73*(1.-t)+.96*.96*t+4.*t*(1.-t)*.29);
                    rx=8.3*r;rz=6.45*r;
                }else{
                    double y=high-std::min(1.02,high*.15),join=keel+.58*(y-keel);
                    double t=std::clamp((cut-keel)/(join-keel),0.,1.);
                    double r=std::sqrt(1.-t+.43*.43*t+4.*t*(1.-t)*.04);
                    rx=6.6*r;rz=4.87*r;
                }
                auto pt=[&](int k){
                    double t=k*(plan::tau/16.);
                    return p+ax*(rx*std::cos(t))+ax.right()*(rz*std::sin(t));
                };
                for(int k=1;k<=16;k++)edge(pt(k-1),pt(k),.72f);
                water.fractional(p,rx*rz*3.14159265359);
            }
        }
    }
    // Discrete ordinates for the stationary action envelope. Along each
    // upwind sweep a path loses energy in obstructed subcells, diffracts
    // laterally and gains new wind sea over finite fetch. A sweep has a
    // positive stencil and does not inject energy at the domain boundary.
    void integrate(const Mask& land){
        std::vector<float> pass(N*N),field(N*N);
        for(unsigned i=0;i<pass.size();i++){
            int cover=__builtin_popcount(land.bits[i]);
            pass[i]=1.f-cover*(1.f/16.f);
            pass[i]*=pass[i];
        }
        for(int j:{-1,0,1})for(int i:{-1,0,1}){
            if(!i&&!j)continue;
            const float length=i&&j?1.41421356f:1.f;
            const float loss=std::exp(-float(dx)*length/4150.f);
            const float ax=i/length,az=j/length;
            auto at=[&](int x,int y){return valid(x)&&valid(y)?field[y*N+x]:1.f;};
            for(int v=0;v<N;v++){
                int y=j<0?N-1-v:v;
                for(int u=0;u<N;u++){
                    int x=i<0?N-1-u:u;
                    float far=at(x-i,y-j);
                    float bend=i&&j?.5f*(at(x-i,y)+at(x,y-j)):
                        .5f*(at(x-i-j,y-j+i)+at(x-i+j,y-j-i));
                    float incoming=(1.f-loss)+loss*(.77f*far+.23f*bend);
                    int k=y*N+x;
                    float f=incoming*pass[k];
                    field[k]=f;
                    auto& q=flow[k];
                    q.mass+=.125f*f;q.x+=.125f*ax*f;q.z+=.125f*az*f;
                }
            }
        }
        // Filter blocked-cell edge coverage over only one neighbour ring,
        // with no wrap. Recover high frequency contact analytically.
        auto filter=[&](int stride){
            for(int line=0;line<N;line++){
                int p=line*(stride==1?N:1);
                Current last=flow[p];
                for(int k=1;k+1<N;k++){
                    p+=stride;
                    auto cur=flow[p],after=flow[p+stride];
                    flow[p]={.25f*(last.mass+after.mass)+.5f*cur.mass,
                             .25f*(last.x+after.x)+.5f*cur.x,
                             .25f*(last.z+after.z)+.5f*cur.z};
                    last=cur;
                }
            }
        };
        filter(1);filter(N);
    }
    void index(){
        for(auto& q:segments)footprint(q,[&](int cell){ids[cell].end++;});
        unsigned count=0;
        for(auto& q:ids){q.begin=count;count+=q.end;q.end=q.begin;}
        address.resize(count);
        for(unsigned i=0;i<segments.size();i++)
            footprint(segments[i],[&](int cell){address[ids[cell].end++]=i;});
    }
    explicit Tide(Mask* surveyed=nullptr):flow(N*N),ids(N*N){
        Mask water;
        foundations(water);
        integrate(water);
        index();
        if(surveyed)surveyed->bits.swap(water.bits);
    }
    Current sample(float x,float z)const{
        float u=x*(1.f/float(dx))+N*.5f-.5f,v=z*(1.f/float(dx))+N*.5f-.5f;
        int i=int(u),j=int(v);u-=i;v-=j;
        if(unsigned(i)>=N-1||unsigned(j)>=N-1)return {1,0,0};
        auto along=[](Current a,Current b,float t){
            return Current{a.mass+(b.mass-a.mass)*t,a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t};
        };
        auto p=&flow[j*N+i];
        return along(along(p[0],p[1],u),along(p[N],p[N+1],u),v);
    }
    struct Contact {float distance=width,nx=0,nz=0,rho=0;};
    Contact nearest(float x,float z)const{
        int u=cell(x),v=cell(z);
        if(!valid(u)||!valid(v))return {};
        auto bucket=ids[v*N+u];
        if(bucket.begin==bucket.end)return {};
        float d2=width*width,sx=0,sz=0,rho=0;
        for(unsigned j=bucket.begin;j<bucket.end;j++){
            auto& e=segments[address[j]];
            float a,b;
            float sq=range2(e,x,z,a,b);
            if(sq>=d2)continue;
            sx=a;sz=b;d2=sq;rho=e.rho;
        }
        if(!rho)return {};
        float d=std::sqrt(d2);
        float denom=1.f/std::max(.0003f,d);
        return {d,sx*denom,sz*denom,rho};
    }
    static const Tide& get(){static const Tide tide;return tide;}
};
inline bool enabled(){
    static const bool stage=[](){auto s="1";return !s||std::atoi(s)>0;}();
    return stage;
}
struct Station {
    const Tide* chart=nullptr;
    V right=V(0),forward=V(0);
    float x=0,z=0,weight=1;
    // Adjacent primary rays usually interrogate one or two of the
    // 44 m survey cells. Share the four source loads and edge traversal
    // without approximating either the position or the shoreline.
    bool coherent(F x,F z,F pixel,geo::Anchorage& out,F& firstU,F& firstV,F& nx,F& nz)const{
        constexpr float cell=float(Tide::dx);
        constexpr int N=Tide::N;
        if(!all((absF(x)<33520.f)&(absF(z)<33520.f)))return false;
        F u=x*(1.f/cell)+N*.5f-.5f,v=z*(1.f/cell)+N*.5f-.5f;
        F i=floorF(u),j=floorF(v),id=j*float(N)+i;
        u=u-i;v=v-j;
        auto pair=[](F grid,int& b){
            float a=grid.v[0];
            float last=grid.v[sizeof(F)/4-1];
            auto first=absF(grid-a)<.5f;
            b=all(first)?-1:all(first|(absF(grid-last)<.5f))?int(last):-2;
            return first;
        };
        int second;
        auto left=pair(id,second);
        auto flow=[&](int k){
            const auto* p=&chart->flow[k];
            auto q=[&](int n){return V(p[n].mass,p[n].x,p[n].z);};
            V a=q(0),b=q(N);
            a=a+(q(1)-a)*u;b=b+(q(N+1)-b)*u;
            return a+(b-a)*v;
        };
        V current;
        if(second!=-2){
            current=flow(int(id.v[0]));
            if(second>=0)current=sel(left,current,flow(second));
        }else{
            // The broad footprint crosses independent bilinear patches.
            // Every active id has already passed the survey bound.
            static_assert(sizeof(Tide::Current)==3*sizeof(float),"packed chart");
            I index=muli(toI(id),3);
            auto value=[&](const float* base){
#ifdef __AVX512F__
                return F(_mm512_i32gather_ps(index,base,4));
#else
                return F(_mm512_i32gather_ps(base,index,4));
#endif
            };
            auto at=[&](int k){
                const auto& n=chart->flow[k];
                return V(value(&n.mass),value(&n.x),value(&n.z));
            };
            V a=at(0),b=at(N);
            a=a+(at(1)-a)*u;b=b+(at(N+1)-b)*u;
            current=a+(b-a)*v;
        }
        F range=64.f,coupling=0.f;
        F sx=0.f,sz=0.f;
        if(any(pixel<6.f)){
            // Find the edge bucket using the same two-rounded division
            // as cell(double). Every boundary in this chart is an exact
            // integer in float. Repair the rare reciprocal boundary case.
            auto index=[](F x){
                F i=floorF(x*(1.f/cell)),edge=i*cell;
                i=i+sel(x<edge,-1.f,sel(x<edge+cell,0.f,1.f));
                return i+N*.5f;
            };
            if(any(((x<0)&(x>-.0000001f))|((z<0)&(z>-.0000001f))))return false;
            F key=index(z)*float(N)+index(x);
            auto first=pair(key,second);
            F best=Tide::width*Tide::width;
            auto batch=[&](int cell,auto lanes){
                auto bucket=chart->ids[cell];
                for(unsigned j=bucket.begin;j<bucket.end;j++){
                    const auto& e=chart->segments[chart->address[j]];
                    F dx=x-e.x,dz=z-e.z;
                    F along=lo(e.length,hi(0.f,dx*e.ux+dz*e.uz));
                    dx=dx-along*e.ux;dz=dz-along*e.uz;
                    F d2=dx*dx+dz*dz;
                    auto nearer=(d2<best)&lanes;
                    sx=sel(nearer,dx,sx);sz=sel(nearer,dz,sz);
                    best=sel(nearer,d2,best);coupling=sel(nearer,F(e.rho),coupling);
                }
            };
            auto near=pixel<6.f;
            batch(int(key.v[0]),first&near);
            if(second>=0)batch(second,(absF(key-float(second))<.5f)&near);
            else if(second==-2){
                auto bits=[](decltype(near) m){
#ifdef __AVX512F__
                    return unsigned(m);
#else
                    return unsigned(_mm512_movemask_ps(m.v));
#endif
                };
                unsigned pending=bits(near)&~bits(first);
                while(pending){
                    unsigned lane=unsigned(__builtin_ctz(pending));
                    float id=key.v[lane];
                    auto group=absF(key-id)<.5f;
                    batch(int(id),group&near);
                    pending&=~bits(group);
                }
            }
            auto occupied=absF(coupling)>0.f;
            F distance=sqrtF(best);
            range=sel(pixel<6.f,sel(occupied,distance,F(Tide::width)),range);
            F gain=1.f/hi(.0003f,distance);
            nx=sel(occupied,sx*gain,F(0));nz=sel(occupied,sz*gain,F(0));
        }
        out.action=current.x;firstU=current.y;firstV=current.z;
        out.range=range;out.coupling=coupling;
        return true;
    }
    static geo::Anchorage ask(const void* ptr,V ray,F pixel){
        const auto& s=*static_cast<const Station*>(ptr);
        F u=dot(s.right,ray)+s.x,v=dot(s.forward,ray)+s.z;
        geo::Anchorage out;
        F firstU=0,firstV=0,nx=0,nz=0;
        if(!s.coherent(u,v,pixel,out,firstU,firstV,nx,nz))for(unsigned i=0;i<sizeof(F)/4;i++){
            float x=u.v[i],z=v.v[i];
            if(!(std::abs(x)<33520.f&&std::abs(z)<33520.f))continue;
            auto a=s.chart->sample(x,z);
            out.action.v[i]=a.mass;
            firstU.v[i]=a.x;firstV.v[i]=a.z;
            if(pixel.v[i]<6.f){
                auto q=s.chart->nearest(x,z);
                out.range.v[i]=q.distance;
                out.coupling.v[i]=q.rho;
                nx.v[i]=q.nx;nz.v[i]=q.nz;
            }
        }
        out.first=s.right*firstU+s.forward*firstV;
        out.out=s.right*nx+s.forward*nz;
        F blend=smooth(242.f,36.f,pixel)*s.weight;
        out.action=mix(1.f,out.action,blend);
        out.first=out.first*blend;
        out.coupling=out.coupling*smooth(6.f,.39f,pixel)*smooth(24.f,2.f,out.range)*s.weight;
        return out;
    }
};
}
