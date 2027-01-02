// Initial humidity and shear, surface energy exchange and ice settling.
// All fields live on the periodic fluid mesh during integration only.
#pragma once
#include "skies.hpp"
#include "sky_airmass.hpp"
namespace cw {
struct SkyForcing {
  bool land, ice, shade=false;
  vector<float> surface;
  // A periodic perturbation with power over a range of physical scales.
  // Keep the same phases, parcels and ground if the grid is refined.
  static vector<float> patch(const CloudBlock& b, int seed, double outer=12500.) {
    const int n = int(b.n);
    vector<float> a(size_t(n * n));
    for (int band = 0; band < 3; ++band) {
      const double cycles = n * b.dx / (outer / (1 << band));
      for (int r = 0; r < 11; ++r) {
        const double angle = M_PI * (r + .45 * disturbance(seed, band, r, 1)) / 11;
        const double k = cycles * (1. + .35 * disturbance(seed, band, r, 2));
        int x = int(std::lround(k * std::cos(angle))), y = int(std::lround(k * std::sin(angle)));
        if (!x && !y) continue;
        const double phi = M_PI * disturbance(seed, band, r, 3);
        vector<double> w(n);
        for (int i = 0; i < n; ++i) w[i] = std::cos(2 * M_PI * (i + .5 * (x+y)) / n + phi);
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
          a[size_t(j*n+i)] += float(w[(x*i+y*j)&(n-1)] / (1 << band));
      }
    }
    double v = 0;
    for (float q : a) v += q*q;
    const float weight = float(n / std::sqrt(std::max(v, 1.e-9)));
    for (float& q : a) q = std::tanh(.65f * q * weight);
    return a;
  }
  // Ice in a cold, weakly stable layer. Vary humidity
  // independently above and below the generating cells. A displaced
  // parcel carries its original potential temperature into the layer.
  // Vapour fed by horizontal convergence in the upper troposphere.
  // A shear across the source layer separates ice generated at different
  // heights. Falling crystals continue to drift through the layers below.
  static void fallStreaks(CloudBlock& b,bool distributed=false) {
    auto cell=[&](int seed,double scale,double outer,double depth) {
      return distributed ? airmass::spectrum(b,seed,outer,depth) : patch(b,seed,scale);
    };
    const auto source=cell(931,78300.,48600.,2860.), edge=cell(937,28600.,20800.,960.);
    const auto upper=cell(941,23600.,21500.,1420.), lower=cell(947,19100.,8700.,620.);
    const auto rising=cell(953,12500.,8800.,420.), cross=cell(967,58100.,43300.,2150.);
    b.each([&](int64_t i,int64_t j,int64_t k,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=b.height(k), h=(z-8640.)/610.;
      const double layer=std::exp(-.57*h*h), tilt=std::tanh(1.33*h);
      const double humidity=.109*source[p]+.038*edge[p]+
        .043*(upper[p]+lower[p]+tilt*(upper[p]-lower[p]));
      b.now[VAPOUR][a]*=float(std::max(.18,1.+humidity));
      b.now[HEAT][a]-=float(.19*rising[p]*layer);
      b.now[W][a]+=float(.16*rising[p]*layer);
      b.now[V][a]+=float((1.71+3.4*cross[p])*tilt+2.7*source[p]+1.2*edge[p]*layer);
      b.now[U][a]+=float((4.21+1.7*edge[p])*tilt+3.3*cross[p]);
    });
  }
  static void crystals(CloudBlock& b) {
    const auto source = patch(b, 271), lower = patch(b, 283), upper = patch(b, 293);
    const auto wave = patch(b, 307), impulse = patch(b, 311);
    b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
      const auto c = size_t(j*b.n+i);
      const double z = b.height(k), c0 = (z - 8660.) / 510.;
      const double layer = std::exp(-.65*c0*c0);
      const double mix = std::clamp(.5 + .55*c0, 0., 1.);
      const double humidity = .115 * source[c] + .15 * (lower[c] + mix*(upper[c]-lower[c]));
      b.now[VAPOUR][a] *= float(1. + humidity);
      b.now[HEAT][a] -= float(.56 * wave[c] * layer);
      b.now[W][a] += float(.67 * impulse[c] * layer);
      b.now[V][a] += float(2.6 * std::tanh(c0*1.6) + .55*lower[c]*layer);
    });
  }
  static double speed(double q, double rho) {
    return (.13 + .32*q/(q+1.6e-5))*std::sqrt(.4/rho);
  }
  // Light non-precipitating ice can also settle. Deposit the outgoing
  // mass into the cell below, so sublimation and latent cooling remain
  // part of the full moist transport equations on the next step.
  static void settle(CloudBlock& b, double dt) {
    #pragma omp parallel for
    for (int64_t j=0;j<b.n;++j) for (int64_t k=0;k<b.m;++k) for (int64_t i=0;i<b.n;++i) {
      const int64_t p=b.at(i,j,k);
      auto flux = [&](int64_t a, int64_t l) {
        const double q = std::max(0.f,b.now[CLOUD][a]);
        const double fall = speed(q,b.rho[l]);
        return b.rho[l]*q*std::min(fall,.9*b.dz/dt);
      };
      const double into = k+1<b.m ? flux(p+b.sheet,k+1) : 0.;
      b.now[CLOUD][p] += float(dt/(b.rho[k]*b.dz)*(into-flux(p,k)));
    }
  }
  // Add only the vertical velocity and buoyancy carried by the newly
  // resolved waves. The fine solve projects their motion and transports
  // the existing moisture, including latent cooling of descending air.
  static void wavePacket(CloudBlock& b) {
    const auto p=patch(b,347,1480.), q=patch(b,349,1120.);
    vector<double> s(b.m), c(b.m);
    for (int k=0;k<b.m;++k) {
      const double z=b.height(k)-8660., strength=std::exp(-z*z/320000.);
      const double phi=z*(2*M_PI/1450.);
      s[k]=strength*std::sin(phi);
      c[k]=strength*std::cos(phi);
    }
    b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
      const auto u=size_t(j*b.n+i);
      b.now[W][a]+=float(1.05*(p[u]*s[k]+q[u]*c[k]));
      b.now[HEAT][a]+=float(.24*(q[u]*s[k]-p[u]*c[k]));
    });
  }
  // A displaced inversion carries both the temperature and moisture profiles.
  void suspended(CloudBlock& b, bool start) {
    surface=patch(b,859,12500.);
    if(!start)return;
    const auto waves=patch(b,883,15100.),small=patch(b,887,4370.);
    const auto vapour=patch(b,907,8770.),lateral=patch(b,911,12700.);
    const auto along=patch(b,919,16100.);
    const auto k=kind_of("shelf");
    const double lid=1370.;
    b.each([&](int64_t i,int64_t j,int64_t l,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=earthly(std::log(b.p0[l]/1.e5));
      const double h=std::clamp(z/lid,0.,1.5);
      const double plume=std::min(h,1.)*std::clamp((1.5-h)*2.,0.,1.);
      const double dz=plume*(111.*waves[p]+64.*small[p]);
      const double q=(z-dz)/lid;
      const double centre=std::max(0.,1.-6.4*(q-.84)*(q-.84));
      const double dq=.00162*centre*(.82*vapour[p]+.36*surface[p]+.18*small[p]);
      b.now[VAPOUR][a]=float(k.damp.at(z-dz)+dq);
      b.now[HEAT][a]+=float(k.potential(z-dz)-k.potential(z)+b.heavy*b.th0[l]*dq);
      b.now[U][a]+=float(2.7*along[p]*std::min(1.,h));
      b.now[V][a]+=float(2.8*lateral[p]*std::min(1.,h));
      b.now[W][a]+=float(.38*small[p]*plume);
    });
  }

  // A finite mixed layer with moist and dry sectors and a sheared top.
  // Advect air on the mesh. Only surface exchange, not cloud shape or
  // column cover, is prescribed after initialization.
  void afternoon(CloudBlock& b, const std::string& kind, bool start) {
    land=true; shade=true;
    surface=patch(b,661,14300.);
    if(!start)return;
    const auto& k=kind_of(kind);
    const auto moist=patch(b,613,24600.), cell=patch(b,659,7600.);
    const auto lid=patch(b,641,15800.), flow=patch(b,673,19200.);
    b.each([&](int64_t i,int64_t j,int64_t l,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=earthly(std::log(b.p0[l]/1.e5)), h=z/2050.;
      const double ramp=std::min(h,1.)*std::clamp((1.6-h)/.6,0.,1.);
      const double lift=ramp*(124.*lid[p]+60.*moist[p]+52.*cell[p]);
      const double under=std::clamp((2350.-(z-lift))/910.,0.,1.);
      const double dq=(.00205*moist[p]+.00071*cell[p])*under;
      b.now[VAPOUR][a]=float(k.damp.at(z-lift)+dq);
      b.now[HEAT][a]+=float(k.potential(z-lift)-k.potential(z)+b.heavy*b.th0[l]*dq+.44*under*surface[p]);
      b.now[V][a]+=float(under*.9*cell[p]+ramp*(2.5*flow[p]+1.5));
      b.now[U][a]+=float(under*(1.15*lid[p]-.5*surface[p]));
    });
  }
  // Radiatively driven low cloud. Rain is allowed to fall through
  // the inversion. Across a moist front, the warm sector supplies
  // stronger entrainment, and wind shear turns the rising parcels.
  void marineFront(CloudBlock& b,bool start){
    const int seed=1153;
    surface=patch(b,seed,62800.);
    if(!start)return;
    const auto front=patch(b,seed+7,79900.),wind=patch(b,seed+9,38300.);
    const auto sea=patch(b,seed+17,54600.),stream=patch(b,seed+43,33100.);
    const auto moisture=patch(b,seed+15,12780.),curls=patch(b,seed+11,6840.);
    const auto heat=patch(b,seed+23,9300.);
    const auto k=kind_of("curl");
    const double lid=1820.;
    b.each([&](int64_t i,int64_t j,int64_t l,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=earthly(std::log(b.p0[l]/1.e5)),h=z/lid;
      const double w=std::tanh(.84*front[p]+.4*surface[p]);
      const double depth=1.38*(.83+.37*w);
      const double humidity=.47*sea[p]+.35*surface[p]+.46*moisture[p]+.28*heat[p];
      const double plume=std::clamp(std::min(h,1.)*(1.6-h)*2.,0.,1.);
      const double displacement=plume*depth*(128.*w+68.*stream[p]+28.*curls[p]+17.*heat[p]);
      const double offset=z-displacement;
      const double dq=.00144*humidity*std::clamp((1.38-offset/lid)*2.,0.,1.)*(1.-.33*std::abs(w));
      b.now[VAPOUR][a]=float(std::max(.00004,k.damp.at(offset)+dq));
      b.now[HEAT][a]=float(k.potential(offset)-k.potential(z)+b.heavy*b.th0[l]*dq+.41*heat[p]*std::max(0.,1.-h));
      b.now[U][a]+=float(2.84*wind[p]+3.1*w*plume+1.85*stream[p]*std::min(h,1.));
      b.now[V][a]+=float(2.9*surface[p]+1.8*wind[p]*plume+1.41*curls[p]*std::min(h,1.));
      b.now[W][a]+=float(.78*(curls[p]+.68*heat[p])*plume);
    });
  }
  // A converging boundary in the inflow. In the moving frame the
  // vertical velocity is obtained from pressure projection. The cold
  // downdrafts and outflow boundaries then evolve with precipitation.
  void front(CloudBlock& b,bool start){
    surface=patch(b,853,23100.);
    if(!start)return;
    const auto gust=patch(b,883,31000.),dry=patch(b,877,21400.);
    const auto wave=patch(b,941,14200.),stream=patch(b,953,40800.);
    b.each([&](int64_t i,int64_t j,int64_t k,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=b.height(k);
      const double depth=std::max(0.,1.-z/3650.);
      const double turn=std::min(1.,z/3600.);
      const double line=2.*M_PI*(double(j)+.5)/double(b.n)+.49*gust[p];
      const double convergence=std::cos(line);
      const double rise=std::max(0.,1.-std::pow((z-1340.)/1370.,2));
      const double humidity=std::max(-.0012, (.0013*dry[p]+.0007*convergence)*depth);
      b.now[VAPOUR][a]+=float(humidity);
      b.now[HEAT][a]+=float((2.15*wave[p]+1.82*convergence+.75*gust[p])*rise
          +b.heavy*b.th0[k]*humidity);
      b.now[V][a]+=float(-6.1*depth*std::sin(line)+2.4*gust[p]*turn);
      b.now[U][a]+=float(3.2*stream[p]*(1.-.53*turn));
    });
  }
  // Organise cumulus congestus along convergent branches of
  // the low-level flow. The upper, dry air tilts the rising
  // columns. Rain cools their outflows in the moist solver.
  void tradeCumulus(CloudBlock& b,bool start){
    surface=patch(b,1381,21400.);
    if(!start)return;
    const auto moisture=patch(b,1397,32100.),cap=patch(b,1399,12800.);
    const auto lift=patch(b,1433,7800.),small=patch(b,1439,3240.);
    const auto breeze=patch(b,1481,42100.),cross=patch(b,1487,26100.);
    const auto kind=kind_of("congestus");
    b.each([&](int64_t i,int64_t j,int64_t k,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=b.height(k), u=std::min(1.,z/4400.);
      const double layer=std::clamp(1.34-z/3510.,0.,1.);
      const double rise=std::max(0.,1.-std::pow((z-1250.)/1240.,2));
      const double offset=earthly(std::log(b.p0[k]/1.e5));
      const double displaced=offset-(layer*(210.*moisture[p]+120.*cap[p])+45.*small[p])*rise;
      const double cloud=std::tanh(.74*moisture[p]+.56*cap[p]+.32*lift[p]);
      const double humidity=std::max(-.00195,kind.damp.at(displaced)-kind.damp.at(offset)+
        layer*(.00143*cloud+.00051*small[p]+.00076*surface[p]));
      b.now[VAPOUR][a]+=float(humidity);
      b.now[HEAT][a]+=float((.97*lift[p]+.76*cap[p]+.41*small[p]+.31*cloud)*rise
        +kind.potential(displaced)-kind.potential(offset)+b.heavy*b.th0[k]*humidity);
      b.now[V][a]+=float(1.58*cross[p]+(4.5+1.57*breeze[p])*u-2.1*surface[p]*layer);
      b.now[U][a]+=float(3.21*breeze[p]+1.34*cap[p]*layer-.91*cross[p]*u);
      b.now[W][a]+=float((.83*lift[p]+.58*small[p])*rise);
    });
  }

  SkyForcing(CloudBlock& b, const std::string& kind, bool start,bool distributed=false) : land(kind=="land"), ice(kind=="cirrus"||kind=="streak") {
    if(distributed && kind=="gaps"){
      land=shade=true;
      airmass::afternoon(b,surface,kind,start);
      return;
    }
    if(distributed && kind=="squall"){
      airmass::front(b,surface,start);
      return;
    }
    if(kind=="congestus"){tradeCumulus(b,start);return;}
    if(kind=="streak"){if(start)fallStreaks(b,distributed); return;}
    if (kind=="gaps") { afternoon(b,kind,start); return; }
    if (kind=="squall"){front(b,start);return;}
    if(kind=="shelf"){suspended(b,start);return;}
    if(kind=="curl"){marineFront(b,start);return;}
    if (ice && start) crystals(b);
    if (ice && !start && b.dx<100.) wavePacket(b);
    if (!land && kind!="marine") return;
    surface = patch(b, land ? 147 : 163);
    if (!start) return;
    const auto moist = patch(b, land ? 179 : 193);
    const auto shear = land ? patch(b, 223) : vector<float>{};
    b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
      const auto c = size_t(j*b.n+i);
      const double height = b.height(k);
      const double part = std::clamp((1. - height / (land ? 2450. : 1950.)) * 2, 0., 1.);
      // A moist patch is cooler at nearly the same virtual temperature.
      // Let the solver transport and entrain this air without resampling it.
      const double dq = (land ? .00155 : .00115) * part * moist[c];
      b.now[VAPOUR][a] += float(dq);
      b.now[HEAT][a] += float(b.heavy * b.th0[k] * dq + .22 * part * surface[c]);
      const double turn = std::clamp((height - 350.) / 1750., 0., 1.);
      // Horizontal shear differs between mixed-layer air masses.
      b.now[V][a] += float((land ? 1.6 + 2.4 * shear[c] : -2.) * turn);
    });
  }
  void flux(CloudBlock& b, double t, double dt) const {
    if (ice) settle(b, dt);
    if (surface.empty()) return;
    // The box follows the air. Advect the stationary surface through it.
    const double x = t * b.sky.along / b.dx;
    const int64_t offset = int64_t(std::floor(x)), mask = b.n - 1;
    const float fraction = float(x - std::floor(x));
    // Warm dry land trades latent heat for sensible heat at fixed energy.
    // Warmer sea water supplies both heat and additional vapour.
    const double ratio = land ? -b.sky.cp * b.pi[0] / b.sky.latent : .065 * b.sky.wet;
    #pragma omp parallel for
    for (int64_t j = 0; j < b.n; ++j) for (int64_t i = 0; i < b.n; ++i) {
      const int64_t p = j*b.n, a = b.at(i,j,0);
      const double s = (1-fraction)*surface[p+((i+offset)&mask)] + fraction*surface[p+((i+offset+1)&mask)];
      const double u = std::hypot(b.now[U][a] + b.sky.along, double(b.now[V][a]), .5);
      const double d = dt * u * b.sky.rub / b.dz * (land ? 3.2 : .58) * s;
      b.now[HEAT][a] += float(d);
      if(shade) {
        // Noon shading by the column's liquid water cuts both sensible
        // and latent surface flux, leaving less heat to seed new thermals.
        double water=0.;
        for(int64_t l=0;l<b.m;++l)
          water+=std::max(0.f,b.now[CLOUD][a+l*b.sheet]) * b.dz*b.rho[l];
        const double loss=dt*u*b.sky.rub/b.dz*(1.-std::exp(-42.*water));
        b.now[HEAT][a]-=float(loss*1.65);
        b.now[VAPOUR][a]-=float(loss*.0028);
      }
      b.now[VAPOUR][a] += float(ratio*d);
    }
  }
};
// Reconstruct damped resolved eddies without adding kinetic energy or
// displacing the inversion as a whole. Only the velocity field is changed.
// The solver then projects and carries the moist air, including latent heat.
inline void reconstruct(CloudBlock& b) {
  // Leave the zero bottom flux and the free atmosphere above the
  // mixed layer and its inversion unchanged.
  constexpr double gain=2.2;
  constexpr int passes=4;
  const int n=b.n,w=n-1,nn=n*n;
  #pragma omp parallel for collapse(2)
  for(int z=0;z<b.m;z++)for(int var=U;var<=W;var++){
    if((var==W&&z==0)||b.height(z)>3100.)continue;
    vector<float> q(nn),p(nn),a(nn),c(nn);
    double sum=0;
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const double u=b.now[var][b.at(x,y,z)];
      q[n*y+x]=u;sum+=u;
    }
    const double mean=sum/nn;
    auto smooth=[&](vector<float>& f){
      for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        int i=n*y+x;
        p[i]=.5f*f[i]+.25f*(f[i-x+((x+1)&w)]+f[i-x+((x-1)&w)]);
      }
      for(int i=0;i<nn;i++)f[i]=.5f*p[i]+.25f*(p[(i+n)&(nn-1)]+p[(i-n)&(nn-1)]);
    };
    a=q;smooth(a);c=a;
    for(int s=0;s<passes;++s)smooth(c);
    // Two bands of the same anelastic velocity. Rebalance the smaller
    // eddies against the large ones at constant mean and variance.
    double e0=0.,e1=0.,avg=0.;
    for(int i=0;i<nn;++i){
      double u=q[i]-mean,v=u+gain*(q[i]-.33*a[i]-.67*c[i]);
      e0+=u*u;e1+=v*v;avg+=v;p[i]=v;
    }
    if(e0<=1.e-14||e1<=1.e-14)continue;
    avg/=nn;
    const double adjust=std::sqrt(e0/std::max(e1-avg*avg*nn,1e-14));
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const int i=y*n+x;
      b.now[var][b.at(x,y,z)]=float(mean+adjust*(p[i]-avg));
    }
  }
}
}  // namespace cw
