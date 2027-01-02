// Physical initial conditions for periodic, pressure-projected moist air.
// These are inputs to the simulation. No camera or renderer samples them.
#pragma once
#include "skies.hpp"

namespace cw::airmass {
  // Initial buoyancy and pressure perturbations on a doubly periodic
  // physical domain. Sample conjugate wave pairs of a continuous
  // isotropic spectrum. The phase belongs to the physical wave vector,
  // so moving to a finer mesh does not draw a different disturbance.
  inline vector<float> spectrum(const CloudBlock& b,int seed,double outer,double depth=0.,bool octave=false){
    const int n=int(b.n),mask=n-1;
    const double extent=b.dx*n;
    vector<float> re(size_t(n)*n),im(re.size());
    // The parent simulation begins at 128 samples per side. Hold
    // the forcing below 3/4 of its Nyquist limit across refinements.
    // A refinement can supply the newly resolved octave separately.
    const int band=std::min(n/2-1,octave?3*n/8:48);
    double energy=0.;
    for(int y=0;y<=band;y++)for(int x=-band;x<=band;x++){
      if(!y&&x<=0)continue;
      const double cycles=std::hypot(double(x),double(y));
      if(cycles>=band||(octave&&cycles<.5*band))continue;
      const double k=cycles*outer/extent;
      // Roll off above the integral scale and below the smallest
      // resolved eddy. The short-wave horizontal energy per octave
      // decreases as k^(-2/3).
      const double taper=std::min(1.,4.*(1.-cycles/band));
      // For a disturbance at height h the horizontal Fourier mode
      // of the pressure potential decays as exp(-|wave| h).
      const double decay=std::exp(-2.*M_PI*cycles*depth/extent);
      const double lower=octave?std::min(1.,8.*(cycles/band-.5)):1.;
      const double amplitude=lower*taper*decay*k*k/std::pow(1.+k*k,5./3.);
      const double angle=M_PI*(disturbance(seed,0,x,y)+double(x+y)/n);
      const int a=y*n+(x&mask),c=((-y)&mask)*n+((-x)&mask);
      re[a]=re[c]=float(amplitude*std::cos(angle));
      im[a]=float(amplitude*std::sin(angle));im[c]=-im[a];
      energy+=2.*amplitude*amplitude;
    }
    b.fft.run(re.data(),im.data(),n,true);
    for(int j=0;j<n;j++)b.fft.run(re.data()+j*n,im.data()+j*n,1,true);
    const double inv=1./std::sqrt(std::max(energy,1.e-20));
    for(auto& q:re)q=float(std::tanh(.65*q*inv));
    return re;
  }
  // Form the inflow on velocity faces from a periodic pressure
  // potential. Its horizontal mean is zero by construction.
  struct Current{vector<float> x,y;};
  inline Current inflow(const CloudBlock& b,const vector<float>& p){
    const int n=int(b.n);
    Current c{vector<float>(p.size()),vector<float>(p.size())};
    double mean=0.;
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const int j=n*y+x;
      c.x[j]=p[j]-p[n*y+((x-1)&(n-1))];
      c.y[j]=p[j]-p[n*((y-1)&(n-1))+x];
      mean+=c.x[j]*c.x[j]+c.y[j]*c.y[j];
    }
    const double scale=n/std::sqrt(std::max(mean,1.e-20));
    for(auto* q:{&c.x,&c.y})for(auto& u:*q)u=float(u*scale);
    return c;
  }
  // Advect moist and dry boundary air with a displaced inversion.
  // Atmospheric pressure sets the gradients along and across a front.
  // The flow converges beneath the inversion and turns aloft. The
  // thermodynamic profiles and the currents evolve together thereafter.
  inline void afternoon(CloudBlock& b,vector<float>& surface,const std::string& kind,bool start){
    surface=spectrum(b,661,24600.);
    if(!start)return;
    const auto& k=kind_of(kind);
    const auto moisture=spectrum(b,613,28800.,780.),cell=spectrum(b,659,7600.,180.);
    const auto lid=spectrum(b,641,21500.,730.),stream=spectrum(b,673,18800.,900.);
    auto pressure=spectrum(b,689,42000.,1440.);
    const auto ripple=spectrum(b,733,15200.,460.);
    for(size_t p=0;p<pressure.size();p++)pressure[p]+=.34f*ripple[p];
    const auto normal=inflow(b,pressure);
    vector<float> u(pressure.size()),v(u.size()),alongX(u.size()),alongY(u.size());
    const int n=int(b.n);
    for(int j=0;j<n;j++)for(int i=0;i<n;i++){
      const int p=j*n+i,west=j*n+((i-1)&(n-1)),south=((j-1)&(n-1))*n+i;
      const int east=j*n+((i+1)&(n-1)),north=((j+1)&(n-1))*n+i;
      const double cross=1./std::max(.55,std::hypot(double(normal.x[p]),double(normal.y[p])));
      u[p]=float(-cross*normal.x[p]*std::tanh(1.38*(pressure[p]+pressure[west])));
      v[p]=float(-cross*normal.y[p]*std::tanh(1.38*(pressure[p]+pressure[south])));
      // Interpolate the orthogonal gradient to staggered wind faces.
      alongX[p]=-.25f*(normal.y[p]+normal.y[west]+normal.y[north]+normal.y[(north/n)*n+west%n]);
      alongY[p]= .25f*(normal.x[p]+normal.x[south]+normal.x[east]+normal.x[(south/n)*n+east%n]);
    }
    b.each([&](int64_t i,int64_t j,int64_t l,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=earthly(std::log(b.p0[l]/1.e5)),h=z/2050.;
      const double ramp=std::min(h,1.)*std::clamp((1.7-h)/.7,0.,1.);
      const double sector=std::tanh((2.55+.72*stream[p])*pressure[p]);
      const double frontal=(1.-sector*sector)*(.77+.26*moisture[p]+.14*stream[p]);
      const double displacement=254.0*lid[p]+74.*cell[p]+161.0*(frontal-.31)-136.*sector;
      const double lift=ramp*displacement;
      const double layer=std::clamp((2490.-(z-lift))/910.,0.,1.);
      const double near=std::clamp((1680.-(z-lift))/1160.,0.,1.);
      const double coast=std::max(0.,1.-std::abs(z-lift-1550.)/780.);
      const double dq=(.00134*moisture[p]+.00041*cell[p]-.00138*sector-0.00035)*layer+0.00476*coast*frontal;
      b.now[VAPOUR][a]=float(k.damp.at(z-lift)+dq);
      b.now[HEAT][a]+=float(k.potential(z-lift)-k.potential(z)+b.heavy*b.th0[l]*dq
                               +near*(.56*surface[p]+.77*sector));
      const double turn=6.85*(.15*near-ramp*(.76+.28*stream[p]));
      b.now[U][a]+=float(near*(.70*lid[p]+1.31*u[p])+turn*alongX[p]+ramp*1.6*stream[p]);
      b.now[V][a]+=float(near*(.49*cell[p]+1.31*v[p])+turn*alongY[p]+ramp*(2.5*stream[p]+.9));
    });
  }
  // Evaporative outflows from a previous round of convection. The
  // pressure excess of a shallow cold pool gives a speed squared of
  // twice its depth times the reduced gravity. Use different ages and
  // cooling strengths, with periodic boundaries and no preferred axis.
  // This initializes air only. Pressure projection, lifting, cloud
  // water, precipitation and new outflows evolve in the moist solver.
  struct Outflow {vector<float> water,u,v;};
  inline Outflow outflows(const CloudBlock& b){
    const int n=int(b.n),nn=n*n;
    const double extent=b.dx*n;
    Outflow result{vector<float>(nn),vector<float>(nn),vector<float>(nn)};
    const double depth=830.,spacing=23800.;
    const int count=std::max(2,int(std::lround(extent*extent/(spacing*spacing))));
    for(int id=0;id<count;id++){
      auto draw=[&](int i){return .5+.5*disturbance(1493,0,id,i);};
      const double x=extent*draw(0),y=extent*draw(1);
      const double q=.00084+.00085*draw(2),age=640.+980.*draw(3);
      const double deficit=q*(b.sky.latent/(b.sky.cp*b.T0[0])+b.heavy);
      const double c=std::sqrt(2.*b.sky.g*depth*deficit);
      const double radius=std::min(.34*extent,c*age);
      const double edge=std::max(depth,.15*radius);
      auto near=[&](double d){return d-extent*std::nearbyint(d/extent);};
      for(int j=0;j<n;j++)for(int i=0;i<n;i++){
        const int p=j*n+i;
        const double dx=near((i+.5)*b.dx-x),dy=near((j+.5)*b.dx-y);
        const double r=std::hypot(dx,dy);
        const double d=(r-radius)/edge;
        const double load=.5*(1.-std::tanh(d));
        result.water[p]=std::max(result.water[p],float(q*load));
        const double flow=c*std::exp(-.5*d*d)/std::max(r,edge);
        result.u[p]+=float(flow*dx);
        result.v[p]+=float(flow*dy);
      }
    }
    return result;
  }
  inline void front(CloudBlock& b,vector<float>& surface,bool start){
    surface=spectrum(b,853,23800.,740.);
    if(!start)return;
    const auto moist=spectrum(b,877,33500.,1870.);
    const auto warm=spectrum(b,941,19200.,1225.);
    const auto stream=spectrum(b,953,40100.,2800.);
    const auto cross=spectrum(b,1181,21100.,1400.);
    const auto dry=spectrum(b,1511,24900.,2100.);
    const auto pool=outflows(b);
    b.each([&](int64_t i,int64_t j,int64_t k,int64_t a){
      const size_t p=size_t(j*b.n+i);
      const double z=b.height(k),low=std::max(0.,1.-z/3650.);
      const double boundary=std::max(0.,1.-z/1660.);
      const double turn=std::min(1.,z/3600.);
      const double rise=std::max(0.,1.-std::pow((z-1340.)/1370.,2));
      // Dry air entrained above the surface inflow limits the
      // vertical growth of small cells. Vary this intrusion with the
      // incoming air mass, tapering to zero under the tropopause.
      const double layer=std::clamp((z-580.)/1490.,0.,1.)*std::clamp((9420.-z)/3600.,0.,1.);
      const double deficit=std::clamp(0.34*(.73+.43*dry[p]-.31*moist[p]),0.,.65);
      const double humidity=(.00156*moist[p]+.00076*warm[p]-.00054)*low
                            -b.now[VAPOUR][a]*deficit*layer;
      const double evaporation=pool.water[p]*boundary;
      // The dry/moist perturbation is neutral in virtual temperature.
      // Evaporating the residual rain conserves moist enthalpy.
      b.now[VAPOUR][a]+=float(humidity+evaporation);
      b.now[HEAT][a]+=float((1.46*warm[p]+.97*moist[p])*rise
          +b.heavy*b.th0[k]*humidity-b.sky.latent*evaporation/(b.sky.cp*b.pi[k]));
      const size_t west=size_t(j*b.n+((i-1)&(b.n-1)));
      const size_t south=size_t(((j-1)&(b.n-1))*b.n+i);
      b.now[U][a]+=float(.5*boundary*(pool.u[p]+pool.u[west])+3.12*stream[p]*(1.-.53*turn));
      b.now[V][a]+=float(.5*boundary*(pool.v[p]+pool.v[south])+2.67*cross[p]*turn);
    });
  }
  // Newly available internal-wave scales on mesh refinement. Only
  // frequencies between the parent cutoff and the child's three-quarter
  // Nyquist limit receive energy. A vertical displacement carries the
  // parcel's potential temperature. Velocity is in phase quadrature.
  // Leave water mass untouched and let the existing pressure projection,
  // latent heat and transport evolve the perturbation before packing.
  inline void waves(CloudBlock& b){
    const int n=int(b.n),m=int(b.m);
    if(m<2)return;
    const double extent=b.dz*m;
    const double horizontal=b.dx*n/(3.*n/8.*std::sqrt(.5));
    const double vertical=std::min(.65*extent,std::sqrt(horizontal*extent*.65));
    const double wave=2.*M_PI/vertical;
    const auto p=spectrum(b,491,horizontal,0.,true);
    const auto q=spectrum(b,499,horizontal,0.,true);
    double p0=0.,q0=0.;
    for(int i=0;i<n*n;i++){p0+=p[i];q0+=q[i];}
    p0/=n*n;q0/=n*n;
    vector<double> wc(m),ws(m),hc(m),hs(m);
    for(int k=0;k<m;k++){
      const int before=std::max(0,k-1),after=std::min(k+1,m-1);
      const double scale=1./((after-before)*b.dz);
      const double gradient=std::max(0.,(b.th0[after]-b.th0[before])*scale);
      const double N2=gradient*b.sky.g/b.th0[k];
      const double omega=std::sqrt(N2/(1.+std::pow(horizontal/vertical,2)));
      const double z=k*b.dz,h=z+.5*b.dz;
      // Set an RMS displacement smaller than the inverse vertical wave number.
      // Use the standing-wave node at both impermeable faces.
      const double growth=.86/wave;
      const double w=growth*omega*std::sin(M_PI*z/extent);
      const double cool=-growth*gradient*std::sin(M_PI*h/extent);
      wc[k]=w*std::cos(wave*z);ws[k]=w*std::sin(wave*z);
      hc[k]=cool*std::cos(wave*h);hs[k]=cool*std::sin(wave*h);
    }
    b.each([&](int64_t i,int64_t j,int64_t k,int64_t a){
      const size_t c=size_t(j*n+i);const double x=p[c]-p0,y=q[c]-q0;
      b.now[W][a]+=float(x*wc[k]+y*ws[k]);
      b.now[HEAT][a]+=float(y*hc[k]-x*hs[k]);
    });
  }
} // namespace cw::airmass
