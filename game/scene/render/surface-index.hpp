#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace peri::footprint {
// Closed balls on a planetary surface, measured in units of its radius.
// Every level gets its candidates from the original support of the same
// objects. Width only chooses a conservative bin. A packet crossing a
// chart boundary sees the same sequence of objects as independent rays.
template<int N> class SurfaceIndex {
    static_assert(N>0&&(N&(N-1))==0);
    using Id=std::uint32_t;
    static constexpr int bins(){
        int sum=0;
        for(int n=N;n;n>>=1)sum+=6*n*n;
        return sum;
    }
    static int base(int n){return 8*(N*N-n*n);}
    struct Run {const Id* first;const Id* end;};
    std::vector<Id> begin,items;
public:
    struct Ball {double x,y,z,radius;};
    static int faceCell(double x,double y,double z){
        const double a[3]={x,y,z};
        const int axis=std::abs(x)>std::abs(y)?(std::abs(x)>std::abs(z)?0:2):
                                                (std::abs(y)>std::abs(z)?1:2);
        const double inv=1./std::max(1.e-30,std::abs(a[axis]));
        auto sub=[&](double v){return std::clamp(int((v*inv+1.)*(.5*N)),0,N-1);};
        return ((2*axis+(a[axis]<0))*N+sub(a[(axis+1)%3]))*N+sub(a[(axis+2)%3]);
    }
    template<class Sources,class Shape> void build(const Sources& sources,Shape shape){
        if(sources.size()>=std::numeric_limits<Id>::max())throw std::length_error("too many surface sources");
        struct Item {Id bin,id;};
        std::vector<Item> placed;
        std::vector<Id> head(bins()+1,0);
        Id id=0;
        for(const auto& source:sources){
            const Ball s=shape(source);
            const double length=std::sqrt(s.x*s.x+s.y*s.y+s.z*s.z);
            if(!(length>0.)||!(s.radius>=0.))throw std::invalid_argument("invalid surface support");
            const double centre[3]={s.x/length,s.y/length,s.z/length};
            const double r=s.radius+std::abs(1.-length);
            // The cone subtended by a ball at unit distance is bounded
            // by the tangent from the planet centre, at asin(radius).
            // A cube cell lies within sqrt(2)/n of its normalised centre
            // because normalisation on one cube face is 1-Lipschitz.
            const auto visit=[&](auto& step,int face,int n,int i,int j)->void{
                const int a=face/2,b=(a+1)%3,c=(a+2)%3;
                const double u=(2.*i+1.)/n-1.,v=(2.*j+1.)/n-1.,w=1./std::sqrt(1.+u*u+v*v);
                const double x=centre[a]-((face&1)?-w:w),y=centre[b]-w*u,z=centre[c]-w*v;
                const double t=r+1./n;
                const double reach=(t>=1.?2.:t*std::sqrt(2./(1.+std::sqrt(1.-t*t))))+
                                   std::sqrt(2.)/n+1.e-9;
                if(x*x+y*y+z*z>reach*reach)return;
                const Id bin=Id(base(n)+(face*n+i)*n+j);
                if(placed.size()>=std::numeric_limits<Id>::max())throw std::length_error("surface index too large");
                ++head[bin+1];
                placed.push_back({bin,id});
                if(n<N)for(int k=0;k<4;k++)step(step,face,2*n,2*i+(k&1),2*j+(k>>1));
            };
            for(int f=0;f<6;f++)visit(visit,f,1,0,0);
            ++id;
        }
        for(std::size_t k=1;k<head.size();k++)head[k]+=head[k-1];
        std::vector<Id> table(placed.size());
        auto where=head;
        for(auto q:placed)table[where[q.bin]++]=q.id;
        items.swap(table);begin.swap(head);
    }
    bool occupied(int bin)const{
        return !begin.empty()&&begin[bin]!=begin[bin+1];
    }
    template<unsigned Lanes> class Query {
        std::array<Run,Lanes> runs{};
        unsigned active=0;
        const SurfaceIndex& index;
        int n=N,offset=0,shift=0;
    public:
        Query(const SurfaceIndex& src,double radius):index(src){
            while(n>1&&radius*n>1.){n>>=1;shift++;}
            offset=base(n);
        }
        void add(int cell){
            const int bin=shift?offset+(((cell/(N*N))*n+((cell/N%N)>>shift))*n+((cell%N)>>shift)):cell;
            if(!index.occupied(bin))return;
            const auto* p=index.items.data();
            const auto* at=p+index.begin[bin];
            for(unsigned k=0;k<active;k++)if(runs[k].first==at)return;
            assert(active<Lanes);
            runs[active++]={at,p+index.begin[bin+1]};
        }
        bool next(Id& id){
            if(!active)return false;
            id=*runs[0].first;
            for(unsigned k=1;k<active;k++)id=std::min(id,*runs[k].first);
            for(unsigned k=0;k<active;){
                auto& row=runs[k];
                if(*row.first==id&&++row.first==row.end)runs[k]=runs[--active];
                else k++;
            }
            return true;
        }
    };
    std::size_t bytes()const{return (begin.size()+items.size())*sizeof(Id);}
};
}
