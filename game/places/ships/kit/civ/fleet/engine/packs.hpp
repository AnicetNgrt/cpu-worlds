#pragma once
// The search among the bodies of a craft: a tree whose nodes have eight children, and at its ends packs of up to eight bodies. Of every body a pack
// keeps the box in its own axes and, for round ones, two ellipses across its long axis: matter lies within the outer and not within the inner one.
// So one step turns down eight bodies the ray only passes, or goes through the opening of, without reading the bodies themselves: those are large
// and lie all over the memory. Everything here is f32 and a little too large, never too small. What is left is asked exactly, by the caller.
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "solid.hpp"
namespace craft {
struct Packs {
    struct Node {float lo[3],hi[3];int a,b;};                    // the tree of two it is made from; b<0: bodies a to a-b-1 (places in order)
    struct Hold {civ::P c,x,y,z,h,mid;double out[2]={0,0},in[2]={0,0};bool clear=false,dear=false;};      // out, in: radii along x and y round mid (in the body's axes); 0: no such ellipse; dear: takes long to ask
    struct Fan {__m256 lo[3],hi[3];int a[8],b[8];};              // b: 0 empty, 1 another fan, -1 a pack; 2 more: clear bodies in it
    struct Pack {__m256 c[3],axis[3][3],h[3],mid[2],out[2],in[2];int first,round,all,clear,dear;};      // first: place in order of the first body; the others are bits, one a body
    std::vector<Fan> fan;std::vector<Pack> pack;
    // Longest side of all: what floats lose anywhere inside is less than `loss`.
    double loss=0;
    template<class Of> void make(const std::vector<Node>& node,const Of& hold){
        if(node.empty())return;const Node& r=node[0];double most=0;for(int k=0;k<3;++k)most=std::max({most,std::abs(double(r.lo[k])),std::abs(double(r.hi[k])),double(r.hi[k])-r.lo[k]});loss=1.2e-6*most+1e-5;
        std::vector<int> many(node.size());for(size_t i=node.size();i-->0;)many[i]=node[i].b<0?-node[i].b:many[size_t(node[i].a)]+many[size_t(node[i].b)];      // children come after their parent
        fan.reserve(node.size()/12+8);pack.reserve(node.size()/8+8);bool c=false;fold(node,many,hold,0,c);}
    static int first(const std::vector<Node>& node,int i){while(node[size_t(i)].b>=0)i=node[size_t(i)].a;return node[size_t(i)].a;}
    template<class Of> int fold(const std::vector<Node>& node,const std::vector<int>& many,const Of& hold,int top,bool& clear){
        const int me=int(fan.size());fan.push_back({});int own[8]{top},n=1;const auto size=[&](int i){const Node& q=node[size_t(i)];const double x=double(q.hi[0])-q.lo[0],y=double(q.hi[1])-q.lo[1],z=double(q.hi[2])-q.lo[2];return x*y+y*z+z*x;};
        while(n<8){int best=-1;double most=-1;for(int i=0;i<n;++i)if(many[size_t(own[i])]>8&&size(own[i])>most)most=size(own[i]),best=i;if(best<0)break;const Node& q=node[size_t(own[best])];own[best]=q.a;own[n++]=q.b;}      // open the largest box first
        alignas(32) float lo[3][8],hi[3][8];int a[8]{},b[8]{};for(int i=0;i<8;++i)for(int k=0;k<3;++k)lo[k][i]=1e30f,hi[k][i]=-1e30f;
        for(int i=0;i<n;++i){const Node& q=node[size_t(own[i])];for(int k=0;k<3;++k)lo[k][i]=q.lo[k],hi[k][i]=q.hi[k];bool c=false;if(many[size_t(own[i])]>8)a[i]=fold(node,many,hold,own[i],c),b[i]=1;else a[i]=put(first(node,own[i]),many[size_t(own[i])],hold,c),b[i]=-1;if(c)b[i]+=b[i]>0?2:-2;clear|=c;}
        Fan& w=fan[size_t(me)];for(int k=0;k<3;++k)w.lo[k]=_mm256_load_ps(lo[k]),w.hi[k]=_mm256_load_ps(hi[k]);for(int i=0;i<8;++i)w.a[i]=a[i],w.b[i]=b[i];return me;}
    template<class Of> int put(int from,int n,const Of& hold,bool& clear){pack.push_back(packed(from,n,loss,hold));clear|=pack.back().clear!=0;return int(pack.size())-1;}
    template<class Of> static Pack packed(int from,int n,double loss,const Of& hold){
        alignas(32) float v[21][8]{};Pack p{};p.first=from;p.all=(1<<n)-1;
        for(int i=0;i<n;++i){const Hold q=hold(from+i);int k=0;for(double x:{q.c.x,q.c.y,q.c.z,q.x.x,q.x.y,q.x.z,q.y.x,q.y.y,q.y.z,q.z.x,q.z.y,q.z.z,q.h.x+loss,q.h.y+loss,q.h.z+loss,q.mid.x,q.mid.y})v[k++][i]=float(x);
            for(int j=0;j<2;++j)v[k++][i]=q.out[j]>0?float(1/((q.out[j]+loss)*1.00001)):0.f;for(int j=0;j<2;++j)v[k++][i]=q.in[j]>2*loss?float(1/((q.in[j]-loss)*.99999)):1e9f;
            if(q.out[0]>0||q.in[0]>2*loss)p.round|=1<<i;if(q.clear)p.clear|=1<<i;if(q.dear)p.dear|=1<<i;}
        __m256 l[21];for(int k=0;k<21;++k)l[k]=_mm256_load_ps(v[k]);for(int k=0;k<3;++k){p.c[k]=l[k];p.h[k]=l[12+k];for(int j=0;j<3;++j)p.axis[k][j]=l[3+3*k+j];}for(int j=0;j<2;++j)p.mid[j]=l[15+j],p.out[j]=l[17+j],p.in[j]=l[19+j];
        return p;}
    // The bodies of a pack that the ray from q along d may meet between 0 and end; near, far: where it comes to them at the earliest, and leaves them at the latest.
    static int ask(const Pack& p,const __m256 (&q)[3],const __m256 (&d)[3],float end,__m256& near,__m256& far){
        const __m256 none=_mm256_set1_ps(-0.f),least=_mm256_set1_ps(1e-9f);__m256 r[3],o[3],v[3],a=_mm256_setzero_ps(),b=_mm256_set1_ps(end);for(int k=0;k<3;++k)r[k]=_mm256_sub_ps(q[k],p.c[k]);
        for(int k=0;k<3;++k){const auto& x=p.axis[k];o[k]=_mm256_fmadd_ps(x[2],r[2],_mm256_fmadd_ps(x[1],r[1],_mm256_mul_ps(x[0],r[0])));v[k]=_mm256_fmadd_ps(x[2],d[2],_mm256_fmadd_ps(x[1],d[1],_mm256_mul_ps(x[0],d[0])));
            const __m256 i=_mm256_div_ps(_mm256_set1_ps(1),_mm256_or_ps(_mm256_max_ps(_mm256_andnot_ps(none,v[k]),least),_mm256_and_ps(none,v[k]))),m=_mm256_mul_ps(_mm256_xor_ps(o[k],none),i),w=_mm256_mul_ps(p.h[k],_mm256_andnot_ps(none,i));
            a=_mm256_max_ps(a,_mm256_sub_ps(m,w));b=_mm256_min_ps(b,_mm256_add_ps(m,w));}
        a=_mm256_mul_ps(a,_mm256_set1_ps(.999998f));b=_mm256_mul_ps(b,_mm256_set1_ps(1.000002f));near=a;far=b;
        int in=_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ))&p.all;if(!(in&p.round))return in;
        // Round bodies: the way within the box must come into the outer ellipse, and must not lie in the inner one from end to end.
        const __m256 x=_mm256_sub_ps(o[0],p.mid[0]),y=_mm256_sub_ps(o[1],p.mid[1]),X=_mm256_mul_ps(x,p.out[0]),Y=_mm256_mul_ps(y,p.out[1]),U=_mm256_mul_ps(v[0],p.out[0]),V=_mm256_mul_ps(v[1],p.out[1]);
        const __m256 s=_mm256_min_ps(b,_mm256_max_ps(a,_mm256_div_ps(_mm256_xor_ps(_mm256_fmadd_ps(X,U,_mm256_mul_ps(Y,V)),none),_mm256_max_ps(_mm256_fmadd_ps(U,U,_mm256_mul_ps(V,V)),_mm256_set1_ps(1e-30f)))));
        const auto gauge=[&](__m256 s,const __m256 (&r)[2]){const __m256 A=_mm256_mul_ps(_mm256_fmadd_ps(v[0],s,x),r[0]),B=_mm256_mul_ps(_mm256_fmadd_ps(v[1],s,y),r[1]);return _mm256_fmadd_ps(A,A,_mm256_mul_ps(B,B));};
        const __m256 one=_mm256_set1_ps(1);const int past=_mm256_movemask_ps(_mm256_cmp_ps(gauge(s,p.out),one,_CMP_GT_OQ)),within=_mm256_movemask_ps(_mm256_and_ps(_mm256_cmp_ps(gauge(a,p.in),one,_CMP_LT_OQ),_mm256_cmp_ps(gauge(b,p.in),one,_CMP_LT_OQ)));
        return in&~(p.round&(past|within));}
    // Calls test(place in order) for the bodies the ray may meet between start and t, nearest boxes first; t is the caller's and shrinks as he finds something. test true: enough.
    // Bodies that take long wait until all others are asked: often one of those stops the ray before it comes to them.
    // only: 0 all bodies, 1 all but the clear ones, 2 the clear ones.
    template<class T> bool each(const Node& r,civ::P o,civ::P d,const double (&inv)[3],double start,const double& t,bool any,int only,T test)const{
        const double O[3]={o.x,o.y,o.z};double at=start,out=t;for(int k=0;k<3;++k){const double x=(r.lo[k]-O[k])*inv[k],y=(r.hi[k]-O[k])*inv[k];at=std::max(at,std::min(x,y));out=std::min(out,std::max(x,y));}if(at>out)return false;
        const double D[3]={d.x,d.y,d.z};__m256 from[3][2],turn[3],q[3],way[3];bool back[3];                  // counted from where the ray enters the whole, so floats are fine enough from any distance; the rest of their error goes into the boxes
        for(int k=0;k<3;++k){const double s=O[k]+D[k]*at,e=2.4e-7*std::abs(s)+1e-6;back[k]=inv[k]<0;from[k][0]=_mm256_set1_ps(float(s+e));from[k][1]=_mm256_set1_ps(float(s-e));turn[k]=_mm256_set1_ps(float(inv[k]));q[k]=_mm256_set1_ps(float(s));way[k]=_mm256_set1_ps(float(D[k]));}
        struct Wait {int a,b;float t;} st[400],late[32];int n=0,m=0;st[n++]={0,1,0};const auto limit=[&]{return float(std::min(1e30,t-at))*1.000001f+1e-6f;};float end=limit();
        while(n){const Wait w=st[--n];if(w.t>end)continue;alignas(32) float near[8];
            if(w.b<0){const Pack& p=pack[size_t(w.a)];__m256 a,b;int in=ask(p,q,way,end,a,b);if(only)in&=only==2?p.clear:~p.clear;if(!in)continue;_mm256_store_ps(near,a);
                for(int j=in&p.dear;j&&m<32;j&=j-1){const int i=__builtin_ctz(j);late[m++]={p.first+i,0,near[i]};in&=~(1<<i);}
                while(in){int i=__builtin_ctz(in);if(!any)for(int m=in&(in-1);m;m&=m-1){const int j=__builtin_ctz(m);if(near[j]<near[i])i=j;}in&=~(1<<i);if(near[i]>end)break;if(test(p.first+i))return true;end=limit();}
                continue;}
            const Fan& f=fan[size_t(w.a)];__m256 a=_mm256_setzero_ps(),b=_mm256_set1_ps(end);
            for(int k=0;k<3;++k){const __m256 lo=_mm256_mul_ps(_mm256_sub_ps(f.lo[k],from[k][0]),turn[k]),hi=_mm256_mul_ps(_mm256_sub_ps(f.hi[k],from[k][1]),turn[k]);a=_mm256_max_ps(a,back[k]?hi:lo);b=_mm256_min_ps(b,back[k]?lo:hi);}
            unsigned hit=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,_mm256_mul_ps(b,_mm256_set1_ps(1.000001f)),_CMP_LE_OQ)));if(!hit)continue;_mm256_store_ps(near,a);const int first=n;
            while(hit){const int i=__builtin_ctz(hit);hit&=hit-1;const int b=f.b[i];if(!b||only==2&&(b==1||b==-1))continue;const Wait x{f.a[i],b,near[i]};int j=n++;if(!any)while(j>first&&st[j-1].t<x.t){st[j]=st[j-1];--j;}st[j]=x;}      // the nearest on top
        }
        std::sort(late,late+m,[](const Wait& a,const Wait& b){return a.t<b.t;});for(int i=0;i<m&&late[i].t<=end;++i){if(test(late[i].a))return true;end=limit();}
        return false;}
};
}
