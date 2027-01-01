#pragma once
#include "sky_tile.hpp"
#include "sky_forcing.hpp"
namespace cw {
// Local updrafts within ice-bearing air feed the generating cells. Carry
// that flux down through the sheared wind. Here the bulk extinction at a
// fixed reference radius acts as a tracer proportional to ice mass.
static void deposit(const CloudBlock& b, const SkyTile::Head& t, vector<float>& spread,
                 const vector<double>& u,const vector<double>& v,const vector<double>& speed) {
  const int n=t.n,m=t.m,nn=n*n,w=n-1;
  using Slice=vector<float>;
  constexpr int radius=7, smooth=4;
  constexpr double age=250., persist=.98, gust=.12;
  // Separable periodic tent. Its symmetry gives the same weights on
  // sending and receiving cells, including across both periodic seams.
  auto tent=[&](const Slice& a,int r) {
    Slice h(nn),c(nn);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const int i=y*n+x;float value=a[i]*r;
      for(int d=1;d<r;d++)value+=(r-d)*(a[i-x+((x+d)&w)]+a[i-x+((x-d)&w)]);
      h[i]=value/(r*r);
    }
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const int i=y*n+x;float value=h[i]*r;
      for(int d=1;d<r;d++)value+=(r-d)*(h[x+((y+d)&w)*n]+h[x+((y-d)&w)*n]);
      c[i]=value/(r*r);
    }
    return c;
  };
  // Only the ascent in excess of the neighbourhood drives this
  // redistribution. Weight the kinetic energy by local suspended ice.
  Slice generating(nn);
  vector<double> profile(m);
  double sum=0;
  for(int z=0;z<m;z++){
    Slice resolved(nn);
    for(int i=0;i<nn;i++){
      const auto a=b.at(i%n,i/n,z);
      resolved[i]=.5f*(b.now[W][a]+(z+1<b.m?b.now[W][a+b.sheet]:0.f));
    }
    const auto broad=tent(resolved,smooth);
    for(int i=0;i<nn;i++){
      const auto a=b.at(i%n,i/n,z);
      const double q=b.rho[z]*std::max(0.f,b.now[CLOUD][a]);
      const double lift=std::max(0.,double(resolved[i])-broad[i]);
      const double potential=q*lift*lift;
      generating[i]+=potential;profile[z]+=potential;sum+=potential;
    }
  }
  if(!(sum>0))return;
  // A representative source near the upper edge of that flux.
  int src=0;double total=0;
  for(;src<m-1;++src)if((total+=profile[src])>=sum*.85)break;
  const auto local=tent(generating,radius);
  for(int i=0;i<nn;i++){
    const double ratio=generating[i]/(local[i]+.07*(sum/nn));
    generating[i]=float(ratio*ratio);
  }
  auto at=[&](double x,double y){
    const int l=int(std::floor(x)),b=int(std::floor(y));
    const float h=float(x-l),g=float(y-b);
    auto row=[&](int j){int i=(j&w)*n;return (1-h)*generating[i+(l&w)]+h*generating[i+((l+1)&w)];};
    return (1-g)*row(b)+g*row(b+1);
  };
  vector<double> errors(m),dx(m),dy(m),factor(m);
  // The maximum age is half a conversion lifetime. Use a five-point
  // cell integral where wind shear carries crystals across a voxel.
  constexpr int samples=5;
  for(int z=0;z<m;z++){
    const double seconds=age*-std::expm1(-std::max(0.,double(src-z)*t.step)/(age*std::max(speed[z],.25)));
    factor[z]=.5*seconds/t.wide;
    dx[z]=factor[z]*(u[z]-u[src]);dy[z]=factor[z]*(v[z]-v[src]);
  }
  #pragma omp parallel for schedule(dynamic)
  for(int z=0;z<m;z++) {
    auto* a=spread.data()+z*nn;
    const int lo=std::max(z-1,0),hi=std::min(z+1,m-1);
    const double ddx=.5*(dx[hi]-dx[lo]),ddy=.5*(dy[hi]-dy[lo]);
    Slice aff(nn),out(nn);
    for(int i=0;i<nn;i++){
      const int x=i%n,y=i/n;
      const auto c=b.at(x,y,z);
      if(a[i]<=0.f)continue;
      const double sx=dx[z]+factor[z]*gust*(b.now[U][c]-u[z]);
      const double sy=dy[z]+factor[z]*gust*(b.now[V][c]-v[z]);
      float mix=0.f;
      for(int j=0;j<samples;j++){
        const double offset=(j+.5)/samples-.5;
        mix+=at(x-sx-offset*ddx,y-sy-offset*ddy);
      }
      mix/=samples;
      aff[i]=std::sqrt(a[i])*mix;
    }
    // Proposal i -> j is out[i] * K(i,j) * aff[j]. Each destination
    // accepts only what fits, leaving the balance at the source. Apply
    // both sides of every transfer with that same reduced affinity.
    const auto normal=tent(aff,radius);
    for(int i=0;i<nn;i++)if(normal[i]>1e-22f)out[i]=a[i]*persist/normal[i];
    const auto arrivals=tent(out,radius);
    for(int i=0;i<nn;i++)if(arrivals[i]>0)aff[i]=std::min(aff[i],std::max(t.most-a[i],0.f)/arrivals[i]);
    const auto accepts=tent(aff,radius);
    double before=0,after=0;
    for(int i=0;i<nn;i++){
      before+=a[i];
      a[i]=std::max(0.f,a[i]+aff[i]*arrivals[i]-out[i]*accepts[i]);
      after+=a[i];
    }
    if(before>0)errors[z]=std::abs(after-before)/before;
  }
  const auto e=*std::max_element(errors.begin(),errors.end());
  printf("generating level %d at %.1fm, per-plane conservation error %.3g\n",src,b.height(src),e);
  if(!(e<1.e-5))throw std::runtime_error("ice mass changed during deposition");
}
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
  deposit(b,t,spread,u,v,speed);
  // Close the number of activated ice particles at 65 per litre. Solve
  // their volume-equivalent radius from mass using spheres. Since the
  // reference loss is 1.5 IWC / (rho_ice r), density cancels in r^3.
  // Limit each radius to 22..75 microns as a bulk size approximation.
  constexpr double volume=3*35e-6/(1.5*4*M_PI*65000.);
  auto crossSection=[](float mass){
    return float(35./std::clamp(std::cbrt(mass*volume)*1e6,22.,75.));
  };
  const float bound=std::max(1.f,crossSection(t.most));
  t.most*=bound;
  double before=0.,transported=0.,after=0.;
  vector<uint8_t> columns(plane);
  for(size_t j=0;j<spread.size();++j) {
    before+=extinction[j];transported+=spread[j];
    spread[j]*=crossSection(spread[j]);
    after+=spread[j];
    if(spread[j]>4e-5f)columns[j%plane]=1;
    if(spread[j]>0){
      const float q=127*std::sqrt(spread[j]/t.most);
      tile.thick[j]=int8_t(std::min(127.f,std::round(q)));
    }else if(tile.thick[j]<0 && bound>1.f){
      tile.thick[j]=int8_t(std::round(tile.thick[j]/std::sqrt(bound)));
    }
  }
  if(!(std::abs(before-transported)<=1e-5*before))throw std::runtime_error("ice mass changed during transport");
  printf("ice column extinction, reference and effective radius %.8f %.8f\n",before*t.step/plane,after*t.step/plane);
  t.cover=float(std::count(columns.begin(),columns.end(),uint8_t(1)))/plane;
  extinction.swap(spread);
}
// Keep one guaranteed dry layer outside all support for the growing
// ice field. Trim only before the photon solve, in steps of the light grid.
static void trimIce(SkyTile& tile, vector<float>& extinction) {
  auto& t=tile.head;
  const int plane=t.n*t.n;
  auto dry=[&](int z){
    const auto row=tile.thick.begin()+z*plane;
    return std::all_of(row,row+plane,[](int8_t q){return q<=-26;});
  };
  int first=0,end=t.m;
  while(first<end && dry(first))++first;
  while(end>first && dry(end-1))--end;
  if(first==end||first==0||end==t.m)throw std::runtime_error("ice transport needs more vertical space");
  const int rows=(end-first+2+t.wider-1)/t.wider*t.wider;
  const int start=std::clamp((first+end-rows)/2,0,t.m-rows);
  auto keep=[&](auto& data){
    data.erase(data.begin(),data.begin()+start*plane);
    data.resize(rows*plane);
  };
  keep(extinction);
  keep(tile.thick);
  t.m=rows;
  t.floor+=start*t.step;
  t.top=t.floor+(rows-.5f)*t.step;
}
} // namespace cw
