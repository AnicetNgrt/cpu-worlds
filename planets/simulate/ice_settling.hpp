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
  constexpr double persist=.98;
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
  // Preserve the vertical origin of each plume. A single projected
  // source would leave a copy of the same horizontal shape at every
  // height, including air that never crossed a generating cell.
  vector<Slice> source(m),airU(m),airV(m);
  vector<double> decay(m),activity(m);
  #pragma omp parallel for schedule(dynamic)
  for(int z=0;z<m;++z){
    Slice resolved(nn),along(nn),across(nn);
    for(int i=0;i<nn;++i){
      const auto a=b.at(i%n,i/n,z);
      resolved[i]=.5f*(b.now[W][a]+(z+1<b.m?b.now[W][a+b.sheet]:0.f));
      along[i]=float(b.now[U][a]-u[z]);
      across[i]=float(b.now[V][a]-v[z]);
    }
    const auto broad=tent(resolved,smooth);
    auto& cells=source[z]; cells.resize(nn);
    double sum=0.;
    for(int i=0;i<nn;++i){
      const double q=b.rho[z]*std::max(0.f,b.now[CLOUD][b.at(i%n,i/n,z)]);
      const double lift=std::max(0.,double(resolved[i])-broad[i]);
      const double potential=q*lift*lift;
      cells[i]=float(potential);sum+=potential;
    }
    activity[z]=sum;
    if(sum>0.){
      const auto local=tent(cells,radius);
      for(int i=0;i<nn;++i){
        const double ratio=cells[i]/(local[i]+.07*(sum/nn));
        cells[i]=float(ratio*ratio);
      }
    }
    // A trajectory follows its resolved shear for about one local
    // eddy turnover. Average the air over the same pressure scale.
    airU[z]=tent(along,smooth);
    airV[z]=tent(across,smooth);
    double energy=0.;
    for(int i=0;i<nn;++i)energy+=airU[z][i]*airU[z][i]+airV[z][i]*airV[z][i];
    decay[z]=smooth*t.wide/std::max(.01,std::sqrt(energy/nn));
  }
  auto at=[&](const Slice& field,double x,double y){
    const int l=int(std::floor(x)),b=int(std::floor(y));
    const float h=float(x-l),g=float(y-b);
    auto row=[&](int j){int i=(j&w)*n;return (1-h)*field[i+(l&w)]+h*field[i+((l+1)&w)];};
    return (1-g)*row(b)+g*row(b+1);
  };
  vector<double> errors(m);
  constexpr double lifetime=500.; // inverse bulk conversion rate
  #pragma omp parallel for schedule(dynamic)
  for(int z=0;z<m;z++){
    auto* a=spread.data()+z*nn;
    Slice aff(nn),out(nn);
    // A surviving crystal traverses successive layers. Integrate
    // their mean wind relative to the source with a trapezoidal rule.
    // Fraction lost in each slab gives the weight of that source.
    double age=0.,dx=0.,dy=0.,survive=1.;
    for(int j=z;j<m && survive>1.e-4;++j){
      const double dt=t.step/std::max(.13,speed[j]);
      if(j>z){
        const double across=.5*(dt+t.step/std::max(.13,speed[j-1]));
        dx+=(age+.5*across)*(u[j-1]-u[j])/t.wide;
        dy+=(age+.5*across)*(v[j-1]-v[j])/t.wide;
        age+=across;
      }
      const double next=std::exp(-(age+.5*dt)/lifetime);
      const double weight=survive-next;
      survive=next;
      if(!(activity[j]>0.))continue;
      const double eddy=.5*(decay[z]+decay[j]);
      const double local=-.5*eddy*std::expm1(-age/eddy)/t.wide;
      for(int i=0;i<nn;++i){
        if(a[i]<=0.f)continue;
        // Correct the path for the actual velocity difference between
        // the receiving parcel and the predicted updraft, without
        // advecting the bulk wind a second time.
        const double x=i%n-dx,y=i/n-dy;
        const double px=x-local*(airU[z][i]-at(airU[j],x,y));
        const double py=y-local*(airV[z][i]-at(airV[j],x,y));
        aff[i]+=float(weight*at(source[j],px,py));
      }
    }
    for(int i=0;i<nn;++i)aff[i]*=std::sqrt(a[i]);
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
  printf("height-resolved generating cells, per-plane conservation error %.3g\n",e);
  if(!(e<1.e-5))throw std::runtime_error("ice mass changed during deposition");
}
// One fall speed in the bulk equations represents many crystal sizes.
// Spread their optical cross section around that mean trajectory over
// one conversion time. Different heights follow different winds.
static void disperse(const CloudBlock& b, SkyTile& tile, vector<float>& extinction, bool concentrate) {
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
  if(concentrate)deposit(b,t,spread,u,v,speed);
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
