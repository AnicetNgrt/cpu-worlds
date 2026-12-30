#pragma once
// Finite-volume cubed sphere for the two atmospheric workers. All components
// are resolved in a common Cartesian frame, including at a cube corner.
// Only the wire projection uses equirectangular coordinates.
#include "../core.h"
#include "../render/planet-air.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>
#include <cstdint>
namespace storm {
constexpr double pi=3.14159265358979323846;
using std::min;
using std::max;
using std::vector;
template<class T> struct Point {
    T x,y,z;
    constexpr Point operator+(Point b)const{return {x+b.x,y+b.y,z+b.z};}
    constexpr Point operator-(Point b)const{return {x-b.x,y-b.y,z-b.z};}
    constexpr Point operator*(T g)const{return {x*g,y*g,z*g};}
    constexpr T dot(Point b)const{return x*b.x+y*b.y+z*b.z;}
    constexpr Point cross(Point b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    constexpr Point tangent(Point up)const{return *this-up*dot(up);}
    T length()const{return std::sqrt(dot(*this));}
    Point unit()const{return *this*(T(1)/std::sqrt(dot(*this)+T(1.e-36)));}
    Point<float> single()const{return {float(x),float(y),float(z)};}
};
using P=Point<float>;
using D=Point<double>;
constexpr float sq(float x){return x*x;}
constexpr float bound(float x,float a=0,float b=1){return std::clamp(x,a,b);}
constexpr float ramp(float x){float q=bound(x);return q*q*(3.f-2.f*q);}
constexpr float blend(float a,float b,float t){return a+t*(b-a);}
constexpr float bell(float x){float r=1.f+.125f*x*x;return 1.f/sq(sq(sq(r)));}
inline uint32_t mix32(uint32_t n){
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
inline float random(uint32_t n){return float(mix32(n)>>8)*(1.f/16777216.f);}
inline float wake(P pos,float freq,uint32_t seed){
    P a=pos*freq;
    int x=int(floorf(a.x)),y=int(floorf(a.y)),z=int(floorf(a.z));
    float u=ramp(a.x-x),v=ramp(a.y-y),w=ramp(a.z-z);
    auto line=[&](int y,int z){
        uint32_t k=x*0x739c89a5u+y*0x9578cc3du+z*0x8ea575bdu+seed;
        return blend(random(k),random(k+0x739c89a5u),u);
    };
    return 2.f*blend(blend(line(y,z),line(y+1,z),v),blend(line(y,z+1),line(y+1,z+1),v),w)-1.f;
}
constexpr unsigned W=synoptic::width,H=synoptic::height,stride=synoptic::pitch,plane=synoptic::cells;
constexpr int N=288,count=6*N*N;
constexpr double angle=pi/(2*N);
struct Mesh {
    struct Frame {D n,a,b;};
    struct Edge {P out;float arc;int next,previous,following;};
    struct Cell {P n;float area,inv;Edge edge[4];};
    struct Map {int i[4];float a,b;P east,north;};
    vector<Cell> cell;
    vector<Map> map;
    static constexpr Frame face(int f){
        switch(f){
        case 0:return {{1,0,0},{0,0,-1},{0,1,0}};
        case 1:return {{-1,0,0},{0,0,1},{0,1,0}};
        case 2:return {{0,1,0},{1,0,0},{0,0,-1}};
        case 3:return {{0,-1,0},{1,0,0},{0,0,1}};
        case 4:return {{0,0,1},{1,0,0},{0,1,0}};
        default:return {{0,0,-1},{-1,0,0},{0,1,0}};
        }
    }
    static D point(int f,double x,double y){
        Frame q=face(f);
        return (q.n+q.a*std::tan(angle*(x-.5*N))+q.b*std::tan(angle*(y-.5*N))).unit();
    }
    static int inverse(D n,double& x,double& y){
        double a=std::abs(n.x),b=std::abs(n.y),c=std::abs(n.z);
        int f=a>=b&&a>=c?(n.x<0):(b>=c?2+(n.y<0):4+(n.z<0));
        Frame t=face(f);
        double h=t.n.dot(n);
        x=std::atan2(n.dot(t.a),h)/angle+.5*N-.5;
        y=std::atan2(n.dot(t.b),h)/angle+.5*N-.5;
        return f;
    }
    static int index(int f,int x,int y){
        if(unsigned(x)>=N||unsigned(y)>=N){
            double u,v;
            f=inverse(point(f,x+.5,y+.5),u,v);
            x=std::clamp(int(std::floor(u+.5)),0,N-1);
            y=std::clamp(int(std::floor(v+.5)),0,N-1);
        }
        return x+N*(y+f*N);
    }
    static double triangle(D a,D b,D c){
        return 2.*std::atan2(std::abs(a.cross(b).dot(c)),1.+a.dot(b)+b.dot(c)+c.dot(a));
    }
    static Map mapAt(D n,D east){
        double u,v;
        int f=inverse(n,u,v),x=int(std::floor(u)),y=int(std::floor(v));
        return {{index(f,x,y),index(f,x+1,y),index(f,x,y+1),index(f,x+1,y+1)},
                float(u-x),float(v-y),east.single(),n.cross(east).single()};
    }
    Mesh():cell(count),map(W*H){
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            int f=i/(N*N),x=i%N,y=(i/N)%N;
            D n=point(f,x+.5,y+.5);
            D p[]={point(f,x,y),point(f,x+1,y),point(f,x+1,y+1),point(f,x,y+1)};
            double a=triangle(p[0],p[1],p[2])+triangle(p[0],p[2],p[3]);
            Cell& c=cell[i];
            c.n=n.single();c.area=float(a);c.inv=float(1./a);
            constexpr int ox[]={0,1,0,-1},oy[]={-1,0,1,0};
            for(int j=0;j<4;j++){
                D a=p[j],b=p[(j+1)&3];
                D out=b.cross(a).unit();
                c.edge[j]={out.single(),float(2.*std::asin(.5*(a-b).length())),index(f,x+ox[j],y+oy[j])};
            }
        }
        #pragma omp parallel for schedule(static)
        for(unsigned j=0;j<H;j++){
            double latitude=(double(j)/(H-1)-.5)*pi;
            for(unsigned i=0;i<W;i++){
                double longitude=(double(i)/W-.5)*2.*pi;
                D east{std::cos(longitude),0.,-std::sin(longitude)};
                D n={-east.z*std::cos(latitude),std::sin(latitude),east.x*std::cos(latitude)};
                if(j==0 || j==H-1)n=D{0.,j>0?1.:-1.,0.};
                map[i+W*j]=mapAt(n,east);
            }
        }
        // Verify closed adjacency and use exactly opposite edge normals.
        double area=0.;
        for(int i=0;i<count;i++){
            area+=cell[i].area;
            for(auto& e:cell[i].edge){
                if(e.next<i)continue;
                bool matched=false;
                for(auto& r:cell[e.next].edge)if(r.next==i){
                    if(e.out.dot(r.out)>-.99999f)throw std::runtime_error("sphere face orientation");
                    r.arc=e.arc;r.out=e.out*(-1.f);matched=true;
                    int ia=int(&e-cell[i].edge),ib=int(&r-cell[e.next].edge);
                    e.previous=cell[i].edge[(ia+2)&3].next;
                    e.following=cell[e.next].edge[(ib+2)&3].next;
                    r.previous=e.following;r.following=e.previous;
                }
                if(!matched||e.out.dot(cell[e.next].n-cell[i].n)<0.f)throw std::runtime_error("sphere topology");
            }
        }
        if(std::abs(area-4.*pi)>1.e-6)throw std::runtime_error("sphere area");
    }
};
template<class T> inline T mix(const T& a,const T& b,float t){return a+(b-a)*t;}
template<class T> inline T sample(const T* values,const Mesh::Map& c){
    return mix(mix(values[c.i[0]],values[c.i[1]],c.a),mix(values[c.i[2]],values[c.i[3]],c.a),c.b);
}
inline uint32_t code(float v){return uint32_t(bound(v)*255+.5f);}
inline uint32_t pack(float a,float b,float c,float d){return code(a)|(code(b)<<8)|(code(c)<<16)|(code(d)<<24);}
inline float massCode(float x){float r=std::sqrt(max(0.f,x));return r/(.63f+r);}
} // namespace storm
