// c++ -std=c++17 -O3 -march=x86-64-v4 -ffp-contract=off game/test/cover-grid.cpp -o /tmp/grid && /tmp/grid
#ifdef NDEBUG
#error Assertions required
#endif
#include "../scene/render/cover-grid.hpp"
#include <cassert>
#include <random>
#include <tuple>
#include <vector>

// The union must match an independent scalar projection, including the
// signs, face tie rule, negative cell coordinates and partial SIMD tails.
using Point=std::tuple<int,bool,int,int>;
using Set=std::vector<Point>;
static void unique(Set& s){
    std::sort(s.begin(),s.end());
    s.erase(std::unique(s.begin(),s.end()),s.end());
}
int main(){
    std::mt19937 rnd(424242);
    auto sample=[&](){return float(int(rnd()%20001)-10000)*.0001f;};
    Set expected,actual;
    constexpr double sizes[]={.139,.227,.319,.674,.713,.978,1.63,1.779,3.72,14.7,61.};
    for(int t=0;t<26000;t++){
        const double r=t%3==0?1.42e6:t%3==1?1.e7:14.e6;
        const double cell=sizes[t%11];
        const int nw=2+rnd()%10,nl=2+rnd()%(t%11?8:60);
        const double w=(nw-.25)*.7*cell,l=(nl-.5)*.7*cell;
        const float far=float(10+rnd()%1200);
        const Vec side{sample(),sample(),sample()},along{sample(),sample(),sample()};
        Vec ray{sample(),sample(),sample()};
        double eye[]={r*sample(),r*sample(),r*sample()};
        const int k=t%3;
        eye[k]=t&1?r:-r;
        if(t%7==0){
            eye[(k+1)%3]=t&2?r:-r;
            ray={};
        }
        if(t%13==0){
            eye[(k+1)%3]=eye[(k+2)%3]=0.;ray={};
        }
        actual.clear();expected.clear();
        peri::geo::coverGrid(eye,ray,far,side,along,r,cell,w,l,nw,nl,[&](int a,bool b,int i,int j){
            actual.emplace_back(a,b,i,j);
        });
        for(int q=-nl;q<=nl;q++)for(int p=-nw;p<=nw;p++){
            const double a=w*p/nw,b=l*q/nl;
            const double x=eye[0]+double(ray.x)*far+side.x*a+along.x*b;
            const double y=eye[1]+double(ray.y)*far+side.y*a+along.y*b;
            const double z=eye[2]+double(ray.z)*far+side.z*a+along.z*b;
            const double scale=r/(cell*std::sqrt(x*x+y*y+z*z));
            const int i=int(std::floor(x*scale)),j=int(std::floor(y*scale)),m=int(std::floor(z*scale));
            if(std::abs(z)>=std::max(std::abs(x),std::abs(y)))expected.emplace_back(2,z<0,i,j);
            else if(std::abs(y)>=std::abs(x))expected.emplace_back(1,y<0,m,i);
            else expected.emplace_back(0,x<0,j,m);
        }
        unique(expected);unique(actual);
        assert(expected==actual);
    }
}
