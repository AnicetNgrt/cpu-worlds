#pragma once
// The engine's search tree for anything made of many parts. No ray function loops over all its parts: it gives each part's bounds once (make) and asks only what comes near the ray (ask).
//   civ::PartTree tree;  tree.make(n,[&](int i,double lo[3],double hi[3]){ ...; return true; });            once, when the thing is loaded
//   tree.each(o,d,from,far,pixel,[&](int i){ exact test of part i });                                    per ray
// It only leaves out parts whose box the ray misses between from and far; the others come in rising order, as in a plain loop: the result stays the same to the bit.
// pixel: width of a pixel per metre, for parts that count as soon as half a pixel touches them; 0: the bare ray. Boxes must hold the part with a little room (1e-4 m).
// PERI_CIV_PARTTREE=0: every part, as a plain loop. For the test "same pixels".
#include "solid.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
namespace civ {
struct PartTree {
    typedef double Four __attribute__((vector_size(32)));typedef long long Mask __attribute__((vector_size(32)));
    struct Knot {Four lo[3],hi[3];int to[4];};                   // to: >=0 knot, <0 place ~to of a part, None: empty
    static constexpr int None=0x7fffffff;std::vector<Knot> knots;std::vector<int> loose;      // loose: places of a part always asked (rings)
    struct Box {double lo[3],hi[3];int at;};
    static bool on(){static const bool q=[]{const char* p=std::getenv("PERI_CIV_PARTTREE");return !(p&&*p=='0');}();return q;}
    int grow(std::vector<Box>& b,int a,int z){
        const int me=int(knots.size());knots.push_back({});int cut[5]={a,a,a,a,z};
        const auto split=[&](int x,int y){double lo[3]={1e300,1e300,1e300},hi[3]={-1e300,-1e300,-1e300};for(int i=x;i<y;++i)for(int k=0;k<3;++k){const double m=b[i].lo[k]+b[i].hi[k];lo[k]=std::min(lo[k],m);hi[k]=std::max(hi[k],m);}int axis=0;for(int k=1;k<3;++k)if(hi[k]-lo[k]>hi[axis]-lo[axis])axis=k;
            std::sort(b.begin()+x,b.begin()+y,[&](const Box& p,const Box& q){const double u=p.lo[axis]+p.hi[axis],v=q.lo[axis]+q.hi[axis];return u<v||u==v&&p.at<q.at;});return (x+y)/2;};
        cut[2]=split(a,z);cut[1]=cut[2]-a>1?split(a,cut[2]):cut[2];cut[3]=z-cut[2]>1?split(cut[2],z):z;
        for(int j=0;j<4;++j){const int x=cut[j],y=cut[j+1];double lo[3]={1e300,1e300,1e300},hi[3]={-1e300,-1e300,-1e300};for(int i=x;i<y;++i)for(int k=0;k<3;++k){lo[k]=std::min(lo[k],b[i].lo[k]);hi[k]=std::max(hi[k],b[i].hi[k]);}
            const int to=y<=x?None:y-x==1?~b[x].at:grow(b,x,y);Knot& q=knots[me];q.to[j]=to;for(int k=0;k<3;++k){q.lo[k][j]=lo[k];q.hi[k][j]=hi[k];}}
        return me;
    }
    // Calls take(place of a part) in rising order.
    template<class Take> void ask(P o,P d,double from,double far,double pixel,const Take& take)const{
        int found[512],n=0;bool full=false;for(int i:loose){if(n==512){full=true;break;}found[n++]=i;}
        if(!knots.empty()&&!full){
            const double g=.7072*std::max(0.,pixel),O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z};double up[3],down[3];for(int k=0;k<3;++k){double a=D[k]-g,b=-D[k]-g;if(std::abs(a)<1e-15)a=1e-15;if(std::abs(b)<1e-15)b=1e-15;up[k]=1/a;down[k]=1/b;}
            const Four start=Four{}+from,end=Four{}+far;int stack[256],m=0;stack[m++]=0;
            while(m&&!full){const Knot& q=knots[stack[--m]];Four a=start,b=end;
                for(int k=0;k<3;++k){const Four x=(q.hi[k]-O[k])*up[k],y=(O[k]-q.lo[k])*down[k];if(up[k]>0)b=x<b?x:b;else a=x>a?x:a;if(down[k]>0)b=y<b?y:b;else a=y>a?y:a;}
                const Mask in=a<=b;for(int j=0;j<4;++j)if(in[j]&&q.to[j]!=None){if(q.to[j]>=0){if(m==256){full=true;break;}stack[m++]=q.to[j];}else{if(n==512){full=true;break;}found[n++]=~q.to[j];}}}
        }
        if(full){for(int i=0;i<total;++i)take(i);return;}        // too many for the list: every wire, as before
        std::sort(found,found+n);for(int i=0;i<n;++i)take(found[i]);
    }
    int total=0;
    template<class Take> void each(P o,P d,double from,double far,double pixel,const Take& take)const{if(on())ask(o,d,from,far,pixel,take);else for(int i=0;i<total;++i)take(i);}
    // box(i,lo,hi): writes the bounds of part i; false: it has none, ask it always.
    template<class Bounds> void make(int count,const Bounds& box){
        knots.clear();loose.clear();total=count;std::vector<Box> b;for(int i=0;i<count;++i){Box q;q.at=i;if(box(i,q.lo,q.hi))b.push_back(q);else loose.push_back(i);}
        if(!b.empty())grow(b,0,int(b.size()));
    }
};
}
