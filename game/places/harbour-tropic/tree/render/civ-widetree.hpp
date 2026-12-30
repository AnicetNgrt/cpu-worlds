#pragma once
// A tree with eight boxes per node over everything that moves (people, vehicles, signs). One AVX2 test answers for eight boxes, so a town full of moving things costs a ray that meets none of them two or three tests.
// Switch: PERI_CIV_WIDE=1. Same forms are asked as with the old tree: the boxes are only ever a little larger than the true ones.
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
namespace civcity {
namespace widetree {
inline bool on(){static const bool q=[]{const char* n=std::getenv("PERI_CIV_WIDE");return n&&*n=='1';}();return q;}
constexpr double FAR=8000;                                         // starts farther out than this, metres on one axis, go through the old tree: single precision would be too coarse for them
struct alignas(32) Node {float lo[3][8],hi[3][8];int to[8];int count=0;};      // to: >=0 the next node, else form number -1-to
class Tree {
    struct Leaf {float lo[3],hi[3],mid[3];int form;};
    struct Bound {float lo[3]={1e30f,1e30f,1e30f},hi[3]={-1e30f,-1e30f,-1e30f};
        void add(const float* l,const float* h){for(int k=0;k<3;++k){lo[k]=std::min(lo[k],l[k]);hi[k]=std::max(hi[k],h[k]);}}
        float area()const{const float x=hi[0]-lo[0],y=hi[1]-lo[1],z=hi[2]-lo[2];return x<0?0:x*y+y*z+z*x;}};
    struct Group {int a,e;Bound b;};
    std::vector<Leaf> leaf;std::vector<Node> node;std::vector<float> cost;
    Bound around(int a,int e)const{Bound b;for(int i=a;i<e;++i)b.add(leaf[size_t(i)].lo,leaf[size_t(i)].hi);return b;}
    int cut(int a,int e){                                           // sorts a..e along its longest side, gives the cheapest place to cut
        float l[3]={1e30f,1e30f,1e30f},h[3]={-1e30f,-1e30f,-1e30f};for(int i=a;i<e;++i)for(int k=0;k<3;++k){l[k]=std::min(l[k],leaf[size_t(i)].mid[k]);h[k]=std::max(h[k],leaf[size_t(i)].mid[k]);}
        int k=0;for(int j=1;j<3;++j)if(h[j]-l[j]>h[k]-l[k])k=j;std::sort(leaf.begin()+a,leaf.begin()+e,[k](const Leaf& p,const Leaf& q){return p.mid[k]!=q.mid[k]?p.mid[k]<q.mid[k]:p.form<q.form;});
        Bound b;for(int i=e-1;i>a;--i){b.add(leaf[size_t(i)].lo,leaf[size_t(i)].hi);cost[size_t(i)]=b.area()*float(e-i);}
        b=Bound();int best=(a+e)/2;float least=1e38f;for(int i=a;i<e-1;++i){b.add(leaf[size_t(i)].lo,leaf[size_t(i)].hi);const float c=b.area()*float(i-a+1)+cost[size_t(i+1)];if(c<least){least=c;best=i+1;}}return best;}
    int make(int a,int e,int deep){
        const int me=int(node.size());node.emplace_back();Group g[8];int n=1;g[0]={a,e,around(a,e)};
        while(n<8){int w=-1;float most=-1;for(int i=0;i<n;++i)if(g[i].e-g[i].a>1&&g[i].b.area()>most){most=g[i].b.area();w=i;}if(w<0)break;
            const Group q=g[w];const int m=deep<12?cut(q.a,q.e):(q.a+q.e)/2;g[w]={q.a,m,around(q.a,m)};g[n++]={m,q.e,around(m,q.e)};}
        Node t;for(int i=0;i<8;++i){for(int k=0;k<3;++k){t.lo[k][i]=i<n?g[i].b.lo[k]:0;t.hi[k][i]=i<n?g[i].b.hi[k]:0;}t.to[i]=0;}t.count=n;
        for(int i=0;i<n;++i)t.to[i]=g[i].e-g[i].a==1?-1-leaf[size_t(g[i].a)].form:make(g[i].a,g[i].e,deep+1);
        node[size_t(me)]=t;return me;}
public:
    void clear(){leaf.clear();node.clear();}
    bool ready()const{return !node.empty();}
    template<class P> void add(int form,P lo,P hi){const double l[3]={lo.x,lo.y,lo.z},h[3]={hi.x,hi.y,hi.z};Leaf q;q.form=form;for(int k=0;k<3;++k){q.lo[k]=float(l[k]-.004);q.hi[k]=float(h[k]+.004);q.mid[k]=float((l[k]+h[k])*.5);}leaf.push_back(q);}
    void close(){if(leaf.empty())return;cost.assign(leaf.size(),0);node.reserve(leaf.size()/3+2);make(0,int(leaf.size()),0);leaf.clear();leaf.shrink_to_fit();cost.clear();}
    template<class P> static bool fits(P o){return std::abs(o.x)<FAR&&std::abs(o.y)<FAR&&std::abs(o.z)<FAR;}
    // use(number of a form) for every form whose box may be met, near ones first; ends by returning true. far may shrink meanwhile.
    template<class P,class Use> bool walk(P o,P d,double from,const double& far,Use use)const{
        const auto inv=[](double e){return float(1/(std::abs(e)<1e-14?(e<0?-1e-14:1e-14):e));};
        const __m256 ox=_mm256_set1_ps(float(o.x)),oy=_mm256_set1_ps(float(o.y)),oz=_mm256_set1_ps(float(o.z)),ix=_mm256_set1_ps(inv(d.x)),iy=_mm256_set1_ps(inv(d.y)),iz=_mm256_set1_ps(inv(d.z));
        const int nx=d.x<0,ny=d.y<0,nz=d.z<0;const __m256 start=_mm256_set1_ps(float(from)*.999f),grow=_mm256_set1_ps(1.000002f);
        struct Wait {int node;float t;} st[128];int n=0;st[n++]={0,0};
        while(n){
            const Wait w=st[--n];if(w.t>far)continue;const Node& c=node[size_t(w.node)];
            const auto side=[&](const float* a,__m256 s,__m256 i){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(a),s),i);};
            const __m256 in=_mm256_max_ps(_mm256_max_ps(side(nx?c.hi[0]:c.lo[0],ox,ix),side(ny?c.hi[1]:c.lo[1],oy,iy)),_mm256_max_ps(side(nz?c.hi[2]:c.lo[2],oz,iz),start));
            const __m256 out=_mm256_min_ps(_mm256_min_ps(side(nx?c.lo[0]:c.hi[0],ox,ix),side(ny?c.lo[1]:c.hi[1],oy,iy)),_mm256_min_ps(side(nz?c.lo[2]:c.hi[2],oz,iz),_mm256_set1_ps(float(far))));
            unsigned hit=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(in,_mm256_mul_ps(out,grow),_CMP_LE_OQ)))&((1u<<c.count)-1);if(!hit)continue;
            alignas(32) float t[8];_mm256_store_ps(t,in);int at[8],m=0;for(;hit;hit&=hit-1){const int i=__builtin_ctz(hit);int k=m++;while(k>0&&t[at[k-1]]>t[i]){at[k]=at[k-1];--k;}at[k]=i;}
            for(int k=0;k<m;++k)if(c.to[at[k]]<0&&use(-1-c.to[at[k]]))return true;
            for(int k=m-1;k>=0;--k)if(c.to[at[k]]>=0)st[n++]={c.to[at[k]],t[at[k]]*.999998f};
        }
        return false;
    }
};
}
}
