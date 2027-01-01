#pragma once
#include "sky_tile.hpp"
#include "sky_forcing.hpp"
namespace cw {
// One fall speed in the bulk equations represents many crystal sizes.
// Spread their optical cross section around that mean trajectory over
// one conversion time. Different heights follow different winds.
static void disperse(const CloudBlock& b, SkyTile& tile, vector<float>& extinction) {
  auto& t=tile.head;
  const int n=t.n,m=t.m,plane=n*n;
  // Layer winds are volume means in the moving reference frame.
  vector<double> u(m),v(m),speed(m);
  for(int z=0;z<m;++z) {
    double total=0.;
    for(int y=0;y<n;++y)for(int x=0;x<n;++x) {
      const auto a=b.at(x,y,z);
      u[z]+=b.now[U][a]; v[z]+=b.now[V][a];
      const double q=std::max(0.f,b.now[CLOUD][a]);
      speed[z]+=q*SkyForcing::speed(q,b.rho[z]);
      total+=q;
    }
    u[z]/=plane;v[z]/=plane;
    if(total>0.)speed[z]/=total;
  }
  constexpr double age=500.; // s, inverse of the 0.002 / s auto-conversion
  constexpr int mass[]={1,8,28,56,70,56,28,8,1};
  vector<float> spread(extinction.size(),0);
  // Crystal fall speeds span zero to twice the diagnosed mean. A shear
  // displaces two crystals by half the final velocity difference times
  // their age. Project with the same weights on both sides of each face.
  for(int z=0;z<m;++z)for(int i=0;i<9;++i) {
    const double height=std::clamp(z+age*(i-4)*.25*speed[z]/t.step,0.,double(m-1));
    const int lo=std::min(int(height),m-2);
    const double f=height-lo;
    auto offset=[&](const auto& wind) {
      return .5*age*((1-f)*wind[lo]+f*wind[lo+1]-wind[z])/t.wide;
    };
    const double a=offset(u),d=offset(v);
    const int x0=int(std::floor(a)),y0=int(std::floor(d));
    const float h=float(a-x0),g=float(d-y0);
    for(int k=0;k<2;++k) {
      const float weight=float((k?f:1-f)*mass[i]/256.);
      if (!weight) continue;
      for(int y=0;y<n;++y) {
        const auto* row=extinction.data()+z*plane+y*n;
        auto* p=spread.data()+(lo+k)*plane+((y+y0)&(n-1))*n;
        auto* q=spread.data()+(lo+k)*plane+((y+y0+1)&(n-1))*n;
        for(int x=0;x<n;++x) {
          const float c=weight*row[x];
          const int l=(x+x0)&(n-1),r=(x+x0+1)&(n-1);
          p[l]+=c*(1-g)*(1-h);p[r]+=c*(1-g)*h;
          q[l]+=c*g*(1-h);q[r]+=c*g*h;
        }
      }
    }
  }
  double before=0.,after=0.;
  vector<uint8_t> columns(plane);
  for(size_t j=0;j<spread.size();++j) {
    before+=extinction[j];after+=spread[j];
    if(spread[j]>4e-5f)columns[j%plane]=1;
    if(spread[j]>0){
      const float q=127*std::sqrt(spread[j]/t.most);
      tile.thick[j]=int8_t(std::min(127.f,std::round(q)));
    }
  }
  if(std::abs(before-after)>1e-5*before)throw std::runtime_error("ice mass changed during transport");
  printf("ice column extinction %.8f -> %.8f\n",before*t.step/plane,after*t.step/plane);
  t.cover=float(std::count(columns.begin(),columns.end(),uint8_t(1)))/plane;
  extinction.swap(spread);
}
} // namespace cw
