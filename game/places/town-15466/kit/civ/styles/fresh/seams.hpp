#pragma once
// Two bodies whose faces lie in the same plane, look the same way and overlap: the ray cannot tell which is in front, the picture flickers.
// seams() finds them, settle() moves one of the two faces back by 6 to 10 mm, as a joiner would. Flat faces only: boxes, lofts, ends of cylinders, the flat sides of arches and vaults.
#include "solid.hpp"
#include <array>
#include <functional>
#include <map>
namespace civ {
struct Face {P c,n,q[4];double r=0,area=0;int body=0,side=0;};       // side: 0 +u 1 -u 2 +v 3 -v 4 +w 5 -w
struct Flush {int a,b;Face fa,fb;double area;P at;};
inline void facesOf(const Solid& s,int id,std::vector<Face>& out){
    const auto quad=[&](std::array<P,4> q,int side){Face f;f.body=id;f.side=side;for(int i=0;i<4;++i){f.q[i]=q[size_t(i)];f.c=f.c+q[size_t(i)]*.25;}const P x=(q[2]-q[0]).cross(q[3]-q[1]);f.area=x.size()/2;f.n=x.unit();if(f.n.dot(f.c-s.c)<0)f.n=f.n*-1.;if(f.area>.004)out.push_back(f);};
    if(s.kind==Box||s.kind==Loft||s.kind==Arch||s.kind==Groin||s.kind==Shell){const auto at=[&](int x,int y,int z){double X=x,Z=z;if(s.kind==Loft){X=x*(s.s[0]+s.s[2]*y)+s.s[4]*y;Z=z*(s.s[1]+s.s[3]*y)+s.s[5]*y;}return s.c+s.u*(X*s.h.x)+s.v*(y*s.h.y)+s.w*(Z*s.h.z);};
        for(int e:{1,-1}){quad({at(e,-1,-1),at(e,1,-1),at(e,1,1),at(e,-1,1)},e>0?0:1);quad({at(-1,e,-1),at(1,e,-1),at(1,e,1),at(-1,e,1)},e>0?2:3);quad({at(-1,-1,e),at(1,-1,e),at(1,1,e),at(-1,1,e)},e>0?4:5);}}
    if(s.kind==Cylinder&&s.h.x>.05)for(int e:{1,-1}){Face f;f.body=id;f.side=e>0?2:3;f.c=s.c+s.v*(e*s.h.y);f.n=s.v*double(e);f.r=std::min(s.h.x,s.h.z);f.area=M_PI*f.r*f.r;const P a=s.u*f.r,b=s.w*f.r;f.q[0]=f.c-a-b;f.q[1]=f.c+a-b;f.q[2]=f.c+a+b;f.q[3]=f.c-a+b;out.push_back(f);}
}
inline bool stone(const Solid& s,P o,P n){return s.kind<Arch||within(s,o-n*.003);}      // a vault's side has openings: is there stone behind this point?
inline bool onFace(const Face& f,P p){if(f.r>0)return (p-f.c).size()<f.r;int s=0;for(int i=0;i<4;++i){const double v=(f.q[(i+1)%4]-f.q[i]).cross(p-f.q[i]).dot(f.n);if(std::abs(v)<1e-12)continue;const int t=v>0?1:-1;if(s&&t!=s)return false;s=t;}return true;}
// All overlapping pairs over 100 cm2 that can be seen: nothing right in front of them, not under the ground.
inline std::vector<Flush> seams(const std::vector<Solid>& all,const std::function<double(double,double)>& ground){
    constexpr double C=2.5,flush=.004;std::vector<Face> face;for(size_t i=0;i<all.size();++i)facesOf(all[i],int(i),face);
    using Key=std::array<int,3>;const auto key=[&](double x,double y,double z){return Key{int(std::floor(x/C)),int(std::floor(y/C)),int(std::floor(z/C))};};std::map<Key,std::vector<int>> cell,solid;
    const auto spread=[&](std::map<Key,std::vector<int>>& m,P a,P b,int id){const Key p=key(a.x-.02,a.y-.02,a.z-.02),q=key(b.x+.02,b.y+.02,b.z+.02);for(int i=p[0];i<=q[0];++i)for(int j=p[1];j<=q[1];++j)for(int k=p[2];k<=q[2];++k)m[{i,j,k}].push_back(id);};
    std::vector<std::array<P,2>> box(face.size());for(size_t i=0;i<face.size();++i){P a{1e9,1e9,1e9},b{-1e9,-1e9,-1e9};for(P p:face[i].q){a={std::min(a.x,p.x),std::min(a.y,p.y),std::min(a.z,p.z)};b={std::max(b.x,p.x),std::max(b.y,p.y),std::max(b.z,p.z)};}box[i]={a,b};spread(cell,a,b,int(i));}
    for(size_t i=0;i<all.size();++i){const P r=all[i].reach();spread(solid,all[i].c-r,all[i].c+r,int(i));}
    std::vector<Flush> found;for(const auto& [k,v]:cell)for(size_t x=0;x<v.size();++x)for(size_t y=x+1;y<v.size();++y){const Face *A=&face[size_t(v[x])],*B=&face[size_t(v[y])];if(A->body==B->body||A->n.dot(B->n)<.9998||std::abs((A->c-B->c).dot(A->n))>.05)continue;
        const auto &p=box[size_t(v[x])],&q=box[size_t(v[y])];const P lo{std::max(p[0].x,q[0].x),std::max(p[0].y,q[0].y),std::max(p[0].z,q[0].z)},hi{std::min(p[1].x,q[1].x),std::min(p[1].y,q[1].y),std::min(p[1].z,q[1].z)};if(lo.x>hi.x+.01||lo.y>hi.y+.01||lo.z>hi.z+.01||key(lo.x,lo.y,lo.z)!=k)continue;      // each pair once
        if(A->area>B->area)std::swap(A,B);const P s=A->q[1]-A->q[0],t=A->q[3]-A->q[0];const int n=std::clamp(int(std::ceil(s.size()/.08)),3,60),m=std::clamp(int(std::ceil(t.size()/.08)),3,60);int hit=0;P where;
        for(int i=0;i<n;++i)for(int j=0;j<m;++j){const double u=(i+.5)/n,w=(j+.5)/m;const P o=A->q[0]*((1-u)*(1-w))+A->q[1]*(u*(1-w))+A->q[2]*(u*w)+A->q[3]*((1-u)*w);if(std::abs((o-B->c).dot(B->n))>flush||!onFace(*A,o)||!onFace(*B,o)||!stone(all[size_t(A->body)],o,A->n)||!stone(all[size_t(B->body)],o,B->n))continue;const P e=o+A->n*.009;if(ground(e.x,e.z)>e.y)continue;const auto it=solid.find(key(e.x,e.y,e.z));bool hidden=false;if(it!=solid.end())for(int g:it->second)if(within(all[size_t(g)],e)){hidden=true;break;}if(!hidden){++hit;where=o;}}
        const double area=A->area*hit/(double(n)*m);if(area>.01)found.push_back({A->body,B->body,*A,*B,area,where});}
    return found;
}
inline bool setBack(Solid& s,int side,double e){                     // moves one face inwards; false if the body is too thin for it
    const int axis=side/2;const double sign=side%2?-1:1;double* h=axis==0?&s.h.x:axis==1?&s.h.y:&s.h.z;const P n=axis==0?s.u:axis==1?s.v:s.w;
    if(s.kind==Loft&&axis!=1){double& k=s.s[axis==0?0:1];const double half=k**h;if(half<2*e)return false;k-=e/2/ *h;s.c=s.c-n*(sign*e/2);return true;}
    if(s.kind==Shell||*h<1.5*e)return false;
    if((s.kind==Arch||s.kind==Groin)&&axis!=2){                      // the curve stays where it is, only the side moves
        const double o=*h,k=o-e/2,d=sign*e/2;const auto mid=[&](double& v){v=(v*o+d)/k;};const auto far=[&](double& v){v*=o/k;};
        if(axis==0){mid(s.s[0]);far(s.s[2]);if(s.kind==Arch){if(s.s[6]>0){mid(s.s[4]);far(s.s[6]);}else far(s.s[4]);}}
        else{mid(s.s[1]);far(s.s[3]);if(s.kind==Groin||s.s[6]>0){mid(s.s[5]);far(s.s[7]);}}}
    if(s.kind==Groin&&axis==2){const double o=*h,k=o-e/2;s.s[4]=(s.s[4]*o+sign*e/2)/k;s.s[6]*=o/k;}
    *h-=e/2;s.c=s.c-n*(sign*e/2);return true;
}
// A vault goes behind the wall, not the wall behind the vault.
inline int settle(std::vector<Solid>& all,const std::function<double(double,double)>& ground){      // returns how many are left
    for(int round=0;round<12;++round){const auto v=seams(all,ground);if(v.empty())return 0;std::map<std::pair<int,int>,bool> moved;
        for(size_t i=0;i<v.size();++i){const Flush& s=v[i];const std::pair<int,int> a{s.a,s.fa.side},b{s.b,s.fb.side};if(moved[a]||moved[b])continue;const double e=.006+.002*double((i+size_t(round))%3);const bool va=all[size_t(s.a)].kind>=Arch,vb=all[size_t(s.b)].kind>=Arch,swap=(va!=vb?vb:false)!=(round%4==3);if(setBack(all[size_t(swap?s.b:s.a)],swap?s.fb.side:s.fa.side,e))moved[swap?b:a]=true;else if(setBack(all[size_t(swap?s.a:s.b)],swap?s.fa.side:s.fb.side,e))moved[swap?a:b]=true;}}
    return int(seams(all,ground).size());
}
}
