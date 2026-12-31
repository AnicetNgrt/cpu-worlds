#pragma once
// Light where people walk: street lamps for every town whose file names ways and no lamps. One rule for all: first the ends of the ways, where they cross or reach a door, and the top and foot of stairs,
// widest way first; then the stretches between them. No two lamps closer than half their usual distance. Always the same for the same ways.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
namespace civ::waylamps {
struct Way {double a[3],b[3],wide;int code;};      // from, to, metres wide; code: number * 32 + sides * 2 + 1 for stairs
// post(x, y, z north, to x, to z, height): foot of the post, the way its arm points, metres up to the arm
template<class Post> inline void plan(const std::vector<Way>& way,Post&& post){
    struct Line {size_t first,end;double wide,length;};std::vector<Line> line;
    const auto size=[](const Way& w){return std::hypot(w.b[0]-w.a[0],w.b[2]-w.a[2]);};
    for(size_t i=0;i<way.size();++i){
        const Way& w=way[i];if(!line.empty()&&line.back().end==i){const Way& q=way[i-1];Line& l=line.back();if(q.code>>5==w.code>>5&&std::hypot(q.b[0]-w.a[0],q.b[1]-w.a[1],q.b[2]-w.a[2])<.05){l.end=i+1;l.length+=size(w);l.wide=std::max(l.wide,w.wide);continue;}}
        line.push_back({i,i+1,w.wide,size(w)});
    }
    std::stable_sort(line.begin(),line.end(),[](const Line& a,const Line& b){return a.wide!=b.wide?a.wide>b.wide:a.length>b.length;});
    struct Lamp {double x,y,z;};std::vector<Lamp> lamp;
    const auto put=[&](const Way& w,double k,double apart){
        const double l=size(w);if(l<.3)return;const double x=w.a[0]+(w.b[0]-w.a[0])*k,y=w.a[1]+(w.b[1]-w.a[1])*k,z=w.a[2]+(w.b[2]-w.a[2])*k;
        for(const Lamp& q:lamp)if(std::abs(q.y-y)<4&&std::hypot(q.x-x,q.z-z)<apart)return;
        lamp.push_back({x,y,z});const double side=(w.code>>5)&1?1:-1,sx=-(w.b[2]-w.a[2])/l*side,sz=(w.b[0]-w.a[0])/l*side,off=w.wide>=2?w.wide/2-.18:w.wide/2+.18;      // on a street inside its edge, so that no house stands in the way; beside a path
        post(x+sx*off,y,z+sz*off,-sx,-sz,w.wide>=4?4.4:w.wide>=2?3.8:3.);
    };
    const auto usual=[](double wide){return wide>=4?24.:wide>=2?26.:32.;};
    for(const Line& l:line){const double near=usual(l.wide)*.5;bool stairs=false;for(size_t i=l.first;i<l.end;++i)stairs|=way[i].code&1;if(l.length<6&&!stairs)continue;
        put(way[l.first],0,near);put(way[l.end-1],1,near);
        for(size_t i=l.first;i<l.end;++i)if(way[i].code&1){if(i==l.first||!(way[i-1].code&1))put(way[i],0,near);if(i+1==l.end||!(way[i+1].code&1))put(way[i],1,near);}}
    for(const Line& l:line){const double each=usual(l.wide);const int n=int(l.length/each+.5);double gone=0;int k=1;
        for(size_t i=l.first;i<l.end&&k<n;++i){const double s=size(way[i]);for(;k<n&&l.length*k/n<=gone+s;++k)put(way[i],s>0?(l.length*k/n-gone)/s:0,each*.5);gone+=s;}}
}
}
