// Initial humidity and shear, surface energy exchange and ice settling.
// All fields live on the periodic fluid mesh during integration only.
#pragma once
#include "skies.hpp"
namespace cw {
struct SkyForcing {
  bool land, ice;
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
  SkyForcing(CloudBlock& b, const std::string& kind, bool start) : land(kind=="land"), ice(kind=="cirrus") {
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
