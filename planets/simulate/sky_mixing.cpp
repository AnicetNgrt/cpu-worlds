#include <array>
// Apply once to a released Pelagos atlas, before or after building the weather map.
// g++ -std=c++17 -O3 -ffp-contract=off -fopenmp sky_mixing.cpp -o sky_mixing
// sky_mixing input.near output.near [closure | {fair|trade|ice|closed|open|storm|towers} replacement.sky]
// Precompute the small turbulent displacements on a periodic 3-D grid. The
// cloud atlas supplies the measured fine moisture fluctuations, at 5 m. Folded
// copies do not survive a sequence of incompressible shear flows. Each flow
// displaces one coordinate as a function of the other two, so its Jacobian
// has determinant one and conservative linear remapping preserves the mean.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <utility>
#include <vector>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include "near_volume.hpp"
using namespace cw;
namespace {
constexpr int N=EDDY, mask=N-1;
using Field=std::vector<float>;
void smooth(Field& a,int stride,int steps,int n=N){
  Field b(a.size());
  for(int s=0;s<steps;s++){
    const int width=(n-1)*stride;
    #pragma omp parallel for
    for(int i=0;i<int(a.size());i++) {
      const int j=i&~width;
      b[i]=.25f*(a[j|((i-stride)&width)]+a[j|((i+stride)&width)])+.5f*a[i];
    }
    a.swap(b);
  }
}
void normalize(Field& a,float target){
  double mean=0,var=0;
  for(float x:a)mean+=x;
  mean/=double(a.size());
  for(float x:a)var+=(x-mean)*(x-mean);
  const float scale=float(target/std::sqrt(std::max(var/double(a.size()),1.e-12)));
  for(float& x:a)x=(x-float(mean))*scale;
}
Field wind(int n,int width,float target,uint32_t& seed){
  Field u(n*n);
  for(float& x:u){
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    x=float(seed>>8)*(1.f/16777216.f)-.5f;
  }
  for(int stride:{1,n})smooth(u,stride,2*width*width,n);
  normalize(u,target);
  return u;
}
void refine(int8_t* eddy){
  Field scalar(eddy,eddy+N*N*N),next(scalar.size());
  // Stir moisture with eddies over three octaves, from the large scales
  // downwards. Kolmogorov scaling of the velocity increment goes as L^(1/3).
  uint32_t seed=0x323d2b07u;
  for(int pass=0;pass<9;pass++){
    const int level=2-pass/3;
    const auto u=wind(N,3<<level,3.f*std::cbrt(float(1<<level)),seed);
    // Backtrack adjacent samples along each row. Tangential coordinates do
    // not change during this substep. Interpolate through the periodic seam.
    const int axis=pass%3,dx=axis==0?1:axis==1?N:N*N,dy=axis==0?N:axis==1?N*N:1,dz=axis==0?N*N:axis==1?1:N;
    #pragma omp parallel for
    for(int line=0;line<N*N;line++){
      const int base=dy*(line%N)+dz*(line/N);
      const int shift=int(std::floor(u[line]));const float t=u[line]-float(shift);
      for(int x=0;x<N;x++){
        const int at=x-shift;
        const float r=scalar[base+dx*(at&mask)],l=scalar[base+dx*((at-1)&mask)];
        next[base+dx*x]=r+t*(l-r);
      }
    }
    scalar.swap(next);
  }
  // Dampen wavelengths too short for the near ray step to resolve.
  for(int stride:{1,N,N*N})smooth(scalar,stride,8);
  normalize(scalar,20.f);
  for(size_t i=0;i<scalar.size();i++)eddy[i]=int8_t(std::clamp(std::lround(scalar[i]),-80l,80l));
}
constexpr int bytesPerBrick=2*9*9*9;
using Volume=std::vector<int8_t>;
// Missing bricks contain dry air. Never add, remove or renumber a brick.
Volume unpack(const NearKind& k,const uint8_t* file){
  const int n=k.n,m=k.m,b=n/8;
  auto* base=reinterpret_cast<const int32_t*>(file+k.bricks[0]);
  auto* cells=reinterpret_cast<const int8_t*>(file+k.cells[0]);
  Volume f(n*n*m,-40);
  #pragma omp parallel for
  for(int z=0;z<m;z++)for(int y=0;y<n;y++)for(int x=0;x<n;x+=8){
    const int id=base[(z/8*b+y/8)*b+x/8];if(id<0)continue;
    const auto* row=cells+id*bytesPerBrick+2*(z%8*9+y%8)*9;
    for(int j=0;j<8;j++)f[(z*n+y)*n+x+j]=row[2*j];
  }
  return f;
}
// Regenerate the periodic halos and signed mip chain in near_sky.cpp's format.
// The runtime projected filter subsequently reduces the actual optical depths.
void pack(const NearKind& k,uint8_t* file,Volume a){
  int n=k.n,m=k.m;
  for(int l=0;l<k.levels;l++){
    if(l){
      const int p=n/2,r=(m+1)/2;
      Volume d(p*p*r);
      #pragma omp parallel for
      for(int q=0;q<p*p*r;q++){
        float wet=0,dry=0;
        for(int j=0;j<8;j++){
          int z=std::min(q/p/p*2+j/4,m-1),y=q/p%p*2+(j/2)%2,x=q%p*2+j%2;
          const float v=a[(z*n+y)*n+x];
          if(v>0)wet+=v*v;else dry+=v;
        }
        d[q]=int8_t(std::lround(wet>0?std::sqrt(wet/8):dry/8));
      }
      a.swap(d);n=p;m=r;
    }
    const int b=n/8;
    auto* base=reinterpret_cast<const int32_t*>(file+k.bricks[l]);
    auto* cells=reinterpret_cast<int8_t*>(file+k.cells[l]);
    #pragma omp parallel for
    for(int q=0;q<b*b*((m+7)/8);q++){
      const int id=base[q];if(id<0)continue;
      auto* out=cells+id*bytesPerBrick;
      for(int z=0;z<9;z++)for(int y=0;y<9;y++)for(int x=0;x<9;x++){
        const int Z=q/b/b*8+z,Y=(q/b%b*8+y)&(n-1),X=(q%b*8+x)&(n-1);
        *out=Z<m?a[(Z*n+Y)*n+X]:int8_t(-40);
        out+=2;  // leave the falling rain intact
      }
    }
  }
}
float optical(float value){
  const float v=std::max(0.f,value);
  const float d=v+std::min(v*4.f,16.f);
  return d*d;
}
// Surface-driven eddies lift whole columns of warm cloud. A vertical shear
// dz(x,y) is incompressible. Remapping optical depth preserves the column
// integral and cloud ranking. Rain has its own fall speed and stays behind.
void lift(const NearKind& k,uint8_t* file,uint32_t seed,float metres){
  const int n=k.n,m=k.m,plane=n*n;
  Field dz(plane,0.f);
  // Three bands of turbulence, periodic across the simulated patch.
  for(int scale:{2,5,11}){
    const auto u=wind(n,scale,std::cbrt(float(scale)),seed);
    for(int i=0;i<plane;i++)dz[i]+=u[i];
  }
  normalize(dz,metres/k.step);
  Volume f=unpack(k,file),d=f;
  const auto* base=reinterpret_cast<const int32_t*>(file+k.bricks[0]);
  #pragma omp parallel for
  for(int j=0;j<plane;j++){
    // The short extrapolation above/below a layer must remain in allocated
    // bricks. Keep one dry halo against any sparse neighbour.
    const int b=n/8,cell=(j/n/8)*b+j%n/8;
    const float h=std::clamp(dz[j],-2.5f,2.5f);dz[j]=h;
    const int offset=int(std::floor(h));const float t=h-offset;
    for(int z=0;z<m;z++){
      const int i=z*plane+j;
      if(base[z/8*b*b+cell]<0)continue;
      auto at=[&](int a){return a>=0&&a<m?float(f[a*plane+j]):-40.f;};
      const float a=at(z-offset),c=at(z-offset-1);
      const float energy=optical(a)*(1.f-t)+optical(c)*t;
      const float v=std::sqrt(energy);
      float q=v>0?(v>=20.f?v-16.f:.2f*v):a+t*(c-a);
      if(f[i]<=-EDGE&&q>-EDGE){
        const int x=j%n,y=j/n;
        for(int p=0;p<8;p++){
          const int X=(x-(p&1))&(n-1),Y=(y-((p>>1)&1))&(n-1),Z=z-(p>>2);
          if(Z<0||base[(Z/8*b+Y/8)*b+X/8]<0)q=-EDGE;
        }
      }
      d[i]=int8_t(std::lround(q));
    }
  }
  // Carry the diffuse Monte Carlo radiance with its air column. Direct
  // sunlight will be retraced through the new medium below.
  const int w=k.N,step=w*w*SkyTile::LIGHTS;
  uint8_t* light=file+k.light;
  #pragma omp parallel for
  for(int j=0;j<w*w;j++){
    float deflection=0;
    for(int y=0;y<4;y++)for(int x=0;x<4;x++)deflection+=dz[(4*(j/w)+y)*n+4*(j%w)+x];
    deflection/=64.f;
    // Visit the destination edge first so both source layers remain intact.
    for(int q=0;q<k.M;q++){
      const int z=deflection>0?k.M-q-1:q;
      auto* l=light+z*step+j*SkyTile::LIGHTS;
      const auto* neighbour=light+std::clamp(z+(deflection>0?-1:1),0,k.M-1)*step+j*SkyTile::LIGHTS;
      for(int c=0;c<SkyTile::LIGHTS;c++)l[c]=uint8_t(std::lround(l[c]+std::abs(deflection)*(neighbour[c]-l[c])));
    }
  }
  pack(k,file,std::move(d));
}
void iceCover(NearKind& k,const Volume& f){
  const int m=k.m,plane=k.n*k.n;
  // Solve the same 20 percent direct-beam attenuation test as near_sky.cpp
  // for every column, then invert its distribution for all 256 cover values.
  Field threshold(plane);
  #pragma omp parallel for
  for(int j=0;j<plane;j++){
    float a=-24.f,b=128.f;
    for(int it=0;it<12;it++){
      const float mid=.5f*(a+b);float depth=0;
      for(int i=j;i<m*plane;i+=plane)depth+=optical(f[i]-mid);
      if(depth*k.most*k.step/(127*127)>=.2231f)a=mid;else b=mid;
    }
    threshold[j]=.5f*(a+b);
  }
  std::sort(threshold.begin(),threshold.end());
  k.need[0]=0;
  for(int i=1;i<256;i++){
    const float deficit=threshold[(plane-1)*(255-i)/255];
    const float rank=1.f-(deficit>0.f?std::sqrt(deficit/128.f):deficit/24.f);
    k.need[i]=uint8_t(std::lround(127.5f*rank));
  }
}
// Steady falling ice in a sheared wind. A fraction sublimates on each
// descent, replaced by crystals at the simulated source. The cloud trails
// move with their own air mass at draw time.
void ice(NearKind& k,uint8_t* file){
  const int n=k.n,m=k.m,plane=n*n;
  Volume f=unpack(k,file);
  Field s(f.size()),stage(plane);
  // Integrate a pair of divergence-free crosswinds. Each moves air
  // parallel to its own rows, preserving the mass through periodic
  // boundaries. Falling ice samples both scales of wind as it descends.
  uint32_t seed=0x5dece66du;
  const auto gust=wind(n,7,.53f,seed),eddy=wind(n,16,1.35f,seed);
  for(int z=m-1;z>=0;--z){
    const float descent=1.f-float(z)/(m-1);
    // At 0.5 m/s settling speed, one cell per level is about 0.54 m/s.
    // Shear accelerates the fall streaks and turns them with height.
    if(z+1<m){
      #pragma omp parallel for
      for(int y=0;y<n;y++){
        const float dx=1.6f+6.9f*descent+gust[3*z*n+y]+eddy[z*n+y];
        const int ix=int(std::floor(dx));const float u=dx-ix;
        const float* row=s.data()+(z+1)*plane+y*n;
        for(int x=0;x<n;x++)
          stage[y*n+x]=row[(x-ix)&(n-1)]*(1-u)+row[(x-ix-1)&(n-1)]*u;
      }
    }
    #pragma omp parallel for
    for(int x=0;x<n;x++){
      const float dy=3.1f*(descent-.51f)+gust[(3*z+128)*n+x]+eddy[(z+256)*n+x];
      const int iy=int(std::floor(dy));const float v=dy-iy;
      for(int y=0;y<n;y++){
        const int i=z*plane+y*n+x;
        const float q=std::max(float(f[i]),0.f);
        const float dry=std::max(-float(f[i]),0.f);
        const float fall=stage[((y-iy)&(n-1))*n+x]*(1-v)+stage[((y-iy-1)&(n-1))*n+x]*v;
        s[i]=.215f*q*q+std::max(0.f,.785f*fall-.2f*dry*dry);
      }
    }
  }
  // Diffusion along the wind, across it, and through one vertical layer.
  smooth(s,1,5,n);smooth(s,n,1,n);
  Field v(s.size());
  double before=0,after=0;
  for(int i=plane;i<plane*(m-1);i++){
    v[i]=.25f*(s[i-plane]+s[i+plane])+.5f*s[i];
    before+=f[i]>0?f[i]*f[i]:0;after+=v[i];
  }
  // Restore the integrated condensate of the source layers before quantisation.
  const float ratio=float(before/std::max(1.,after));
  for(int i=0;i<plane*m;i++){
    const float r=std::sqrt(ratio*v[i]);
    const float dry=std::max(0.f,1.f-r/6.f)*std::min(float(f[i]),0.f)*.7f;
    f[i]=i<plane||i>=plane*(m-1)?-EDGE:int8_t(std::clamp(std::lround(r+dry),-127l,127l));
  }
  iceCover(k,f);
  pack(k,file,std::move(f));
}
// Mean single scattering at 4^3 cell resolution. A parallel bundle starts at the
// top of the atmosphere. Each fine beam follows one sun direction across the
// periodic sides. Integrate exactly through each uniform segment and average
// collision energy instead of taking the light on the centre ray.
static void solar(const NearKind& k,uint8_t* file){
  const int n=k.n,m=k.m,w=k.N;
  if(!n)return;
  auto* base=reinterpret_cast<const int32_t*>(file+k.bricks[0]);
  auto* cells=reinterpret_cast<const int8_t*>(file+k.cells[0]);
  std::vector<uint8_t> density(n*n*m);
  #pragma omp parallel for
  for(int z=0;z<m;++z)for(int y=0;y<n;++y)for(int x=0;x<n;x+=8){
    const int brick=base[(z/8*(n/8)+y/8)*(n/8)+x/8];if(brick<0)continue;
    const auto* row=cells+brick*bytesPerBrick+2*(z%8*9+y%8)*9;
    for(int j=0;j<8;j++){
      int t=std::max(0,int(row[j*2])),r=std::max(0,int(row[j*2+1]));
      t+=std::min(t*4,16);
      density[(z*n+y)*n+x+j]=uint8_t(std::lround(std::sqrt(t*t+.01f*r*r)));
    }
  }
  #pragma omp parallel for schedule(dynamic)
  for(int sun=0;sun<SkyTile::SUNS;++sun){
    double d[3];SkyTile::sun(sun,d);
    const double dx=k.step*d[0]/(k.wide*d[2]),dy=k.step*d[1]/(k.wide*d[2]);
    // Partition a grazing beam where it would otherwise skip a whole cell.
    const int steps=std::max(1,int(std::ceil(std::max(std::fabs(dx),std::fabs(dy)))));
    float lost[256],tau[256];
    for(int j=0;j<256;j++){
      tau[j]=float(k.most*k.step*j*j/(127*127*d[2]*steps));
      lost[j]=-std::expm1(-tau[j]);
    }
    Field beam(n*n,1.f),energy(w*w,0.f),weight(w*w,0.f),pass(w*w,0.f);
    for(int z=m-1;z>=0;--z){
      for(int q=0;q<steps;++q){
        const double h=double(z)+1.-(q+.5)/steps;
        const int ax=int(std::lround(-h*dx)),ay=int(std::lround(-h*dy));
        for(int y=0;y<n;y++){
          const uint8_t* row=density.data()+(z*n+y)*n;
          float* ray=beam.data()+((y+ay)&(n-1))*n;
          for(int i=0;i<n;i+=4){
            float e=0,t=0,p=0;
            for(int j=0;j<4;j++){
              const int x=i+j,r=row[x];float& incident=ray[(x+ax)&(n-1)];
              const float absorbed=incident*lost[r];
              e+=absorbed;t+=tau[r];p+=incident;
              incident-=absorbed;
            }
            const int c=(y/4)*w+i/4;
            energy[c]+=e;weight[c]+=t;pass[c]+=p;
          }
        }
      }
      if(z%4==0)for(int i=0;i<w*w;i++){
        const float free=pass[i]/(64*steps),scatter=weight[i]>1.e-6f?energy[i]/weight[i]:free;
        const float light=std::clamp(scatter,0.f,1.f);
        file[k.light+(z/4*w*w+i)*SkyTile::LIGHTS+3*sun]=uint8_t(std::lround(255*std::sqrt(std::sqrt(std::sqrt(light)))));
        energy[i]=weight[i]=pass[i]=0;
      }
    }
  }
}
void require(bool ok){
  if(!ok)throw std::runtime_error("expected a complete CWNEAR05 Pelagos sky");
}
void check(const NearHead& h,const uint8_t* file,bool packed=false){
  auto range=[&](int64_t start,int64_t count){require(start>=int64_t(sizeof h)&&count>=0&&start<=h.map-count);};
  range(h.eddies,N*N*N);
  require(h.kind[0].n&&h.kind[1].n&&h.kind[2].n);
  for(int id=0;id<h.kinds;id++){
    const NearKind& k=h.kind[id];if(!k.n)continue;
    require(k.n>=256&&k.n<=1024&&(k.n&(k.n-1))==0&&k.m>=4&&k.m<=256&&k.N==k.n/4&&k.M==k.m/4&&k.m%4==0&&k.levels==6);
    require(k.step>0&&k.step<500&&k.wide>1&&k.wide<500&&k.most>0&&k.most<1);
    range(k.columns,int64_t(k.N)*k.N*4);
    range(k.light,int64_t(k.N)*k.N*k.M*SkyTile::LIGHTS);
    int m=k.m;
    for(int l=0;l<k.levels;l++,m=(m+1)/2){
      const int b=(k.n>>l)/8,count=b*b*((m+7)/8);
      range(k.bricks[l],4*count);require(k.bricks[l]%4==0);
      auto* block=reinterpret_cast<const int32_t*>(file+k.bricks[l]);
      int used=0;
      for(int q=0;q<count;q++)if(block[q]>=0)require(block[q]==used++);else require(id!=ICE||packed);
      range(k.cells[l],int64_t(used)*bytesPerBrick);
    }
  }
}
void mix(NearHead& h,std::vector<uint8_t>& data){
  refine(reinterpret_cast<int8_t*>(data.data()+h.eddies));
  ice(h.kind[8],data.data());
  // Standard deviations of base displacement in metres for trade, fair
  // and street cumulus. Deep convection and stratiform decks stay resolved.
  lift(h.kind[0],data.data(),0xa48176d2u,35.f);
  lift(h.kind[1],data.data(),0xb9362c4du,42.f);
  lift(h.kind[2],data.data(),0x1af52b07u,44.f);
  // Open and closed cells can occupy adjacent parts of a marine deck.
  // Their source simulations covered one and four weather cells per
  // side on equal grids. Map both to the geometric mean scale before
  // tracing sunlight. The vertical profiles and column depths stay put.
  auto& closed=h.kind[5];
  auto& open=h.kind[6];
  require(closed.n>0 && closed.n==open.n && closed.span==1 && open.span==4);
  closed.wide=open.wide=std::sqrt(closed.wide*open.wide);
  closed.span=open.span=2;
  for(int k=0;k<h.kinds;k++){
    NearKind& t=h.kind[k];
    // The rank curve may remove whole clouds. Expanding it beyond
    // the available columns turns dry gaps into a bright contour at
    // the edge of a denser deck. Bound the curve itself, including
    // the samples that arrive from adjacent, wetter cells.
    if(t.n && t.cover<1.f)
      for(auto& q:t.need)q=std::min(q,uint8_t(128));
    solar(t,data.data());
  }
}
// Rebuild just one simulated deck in a finished atlas. All offsets are
// absolute, including the eddy volume inside the tower record. Neither the
// existing volumes nor the weather map pass through a second mixing step.
void adjust(NearKind& k,int64_t delta){
  for(int l=0;l<k.levels;l++){k.bricks[l]+=delta;k.cells[l]+=delta;}
  k.light+=delta;k.columns+=delta;
}
// Sample the transmission of the actual packed finest grid. Each native
// column includes its clear intervals and its own precipitation. The
// forecast's fractional cover is an area, so invert an aperture average of
// exp(-tau), never a threshold count or exp(-mean(tau)).
void apertureCover(NearKind& k,uint8_t* file){
  const int n=k.n,m=k.m,w=n/8;
  const auto* blocks=reinterpret_cast<const int32_t*>(file+k.bricks[0]);
  const auto* cells=reinterpret_cast<const int8_t*>(file+k.cells[0]);
  uint8_t* columns=file+k.columns;
  for(int i=0;i<k.N*k.N;++i){
    columns[4*i]=columns[4*i+1]=0;
    columns[4*i+2]=239;
    columns[4*i+3]=255;
  }
  k.cover=1.f;
  constexpr int steps=96;
  constexpr float rate=64.f;
  std::array<float,steps+1> loss{},drizzle{};
  for(int i=0;i<=steps;i++){
    const float d=1.f-i/rate;
    loss[i]=d>0.f?d*d*128.f:24.f*d;
    drizzle[i]=.1f*std::clamp(1.f-loss[i]*(1.f/90.f),0.f,1.f);
  }
  // One accumulator per row keeps sums independent of OpenMP scheduling.
  std::vector<std::array<double,steps+1>> rows(n);
  const float scale=k.most*k.step/(127.f*127.f);
  #pragma omp parallel for schedule(static)
  for(int y=0;y<n;y++){
    auto& row=rows[y];
    for(int x=0;x<n;x++){
      std::array<float,steps+1> depth{};
      for(int z=0;z<m;z++){
        const int id=blocks[(z/8*w+y/8)*w+x/8];
        if(id<0)continue;
        const auto* a=cells+id*bytesPerBrick+2*((z%8*9+y%8)*9+x%8);
        if(a[0]<=-12&&a[1]<=0)continue;
        const float water=a[0],rain=a[1];
        #pragma omp simd
        for(int i=0;i<=steps;i++){
          const float v=std::max(0.f,water-loss[i]);
          const float r=rain*drizzle[i];
          depth[i]+=optical(v)*std::min(1.f,v*.05f)+r*r;
        }
      }
      for(int i=0;i<=steps;i++)row[i]+=1.-std::exp(-double(depth[i])*scale);
    }
  }
  std::array<double,steps+1> opacity{};
  for(const auto& row:rows)for(int i=0;i<=steps;i++)opacity[i]+=row[i]/(double(n)*n);
  // A finite tile can run out of droplets before every ray is cloudy.
  // Stop at its support. A monotone floor on the inverse sensitivity
  // avoids a jump through a dry gap into a second layer of cloud.
  const double end=opacity.back();
  for(int i=0;i<=steps;i++)opacity[i]=.90*opacity[i]+.10*end*i/steps;
  k.need[0]=0;
  for(int j=1,i=1;j<256;j++){
    const double area=std::min(end,double(j)/255.);
    while(i<steps&&opacity[i]<area)++i;
    const double f=std::clamp((area-opacity[i-1])/std::max(1.e-12,opacity[i]-opacity[i-1]),0.,1.);
    k.need[j]=uint8_t(std::lround(127.5*(i-1+f)/rate));
    require(k.need[j]>=k.need[j-1]);
  }
}
void finish(NearHead& h,uint8_t* file){
  auto* p=reinterpret_cast<NearPlace*>(file+h.map);
  unsigned low=0;
  for(int i=0;i<6*h.weather*h.weather;i++)low|=1u<<(p[i].kind&15);
  for(int i=0;i<h.kinds;i++)if(h.kind[i].n&&(low&(1u<<i)))apertureCover(h.kind[i],file);
}
void replace(NearHead& h,std::vector<uint8_t>& data,int id,const char* path){
  std::ifstream input(path,std::ios::binary);
  SkyTile::Head t{};
  require(bool(input.read(reinterpret_cast<char*>(&t),sizeof t))&&!std::memcmp(t.magic,"CWSKY001",8));
  require(t.n>=256&&t.n<=1024&&(t.n&(t.n-1))==0&&t.m>=8&&t.m<=256&&t.m%4==0&&t.wider==4&&(t.rainy==0||t.rainy==1));
  require(t.step>0&&t.step<500&&t.wide>1&&t.wide<500&&t.most>0&&t.most<1);
  require(t.cover>0&&t.cover<=1&&t.base>=t.floor&&t.top>t.base&&t.top<=t.floor+t.step*t.m+.01f);
  const bool marine=id==CLOSED||id==OPEN;
  // A single marine sounding can lie on either side of broken cover.
  // The actual column response below determines the reachable opacity.
  const int64_t count=int64_t(t.n)*t.n*t.m;
  input.seekg(0,std::ios::end);
  require(input.tellg()==int64_t(sizeof t)+count*(1+t.rainy)+count/64*SkyTile::LIGHTS);
  const auto tile=SkyTile::read(path);

  auto& k=h.kind[id];
  const int64_t begin=k.bricks[0];
  const int64_t end=(k.columns+4LL*k.N*k.N+4095)&~4095LL;
  require(k.n&&begin>=int64_t(sizeof h)&&begin<end&&end<=h.map&&begin%4096==0);
  if(id==TOWERS)require(h.eddies>=begin&&h.eddies+N*N*N<=end);
  else require(h.eddies>=end||h.eddies+N*N*N<=begin);
  for(const auto& q:h.kind)if(q.n&&(&q!=&k))
    require(q.bricks[0]>=end||q.columns+4LL*q.N*q.N<=begin);

  // The new section starts at a page boundary. Pack relative to zero,
  // then move it and all following sections to their final positions.
  std::unique_ptr<FILE,int(*)(FILE*)> temp(std::tmpfile(),std::fclose);
  require(bool(temp));
  Out out{temp.get()};
  k={};
  std::vector<double> curve;double depth=0;
  packVolume(out,h,id,tile,curve,depth,id!=ICE);
  out.even();
  require(k.span==1||k.span==2||k.span==4||k.span==8);
  if(id==ICE)iceCover(k,tile.thick);
  else if(!marine)for(auto& q:k.need)q=std::min(q,uint8_t(128));
  const int64_t delta=begin+out.at-end;
  require(h.map+delta<(1LL<<30));
  if(delta>0)data.resize(h.bytes+delta);
  std::memmove(data.data()+end+delta,data.data()+end,h.bytes-end);
  if(delta<0)data.resize(h.bytes+delta);
  std::rewind(temp.get());
  require(std::fread(data.data()+begin,1,out.at,temp.get())==size_t(out.at));
  for(auto& q:h.kind)if(q.n&&q.bricks[0]>=end)adjust(q,delta);
  adjust(k,begin);

  if(id==TOWERS)h.eddies+=begin;
  else if(h.eddies>=end)h.eddies+=delta;
  h.map+=delta;h.bytes+=delta;
  check(h,data.data(),true);
  solar(k,data.data());
}
} // namespace
int main(int argc,char** argv)try{
  int id=-1;
  if(argc==5)for(int slot:{TRADE,FAIR,ICE,CLOSED,OPEN,STORM,TOWERS})if(!std::strcmp(argv[3],NAMES[slot]))id=slot;
  const bool apply=argc==4&&!std::strcmp(argv[3],"closure");
  if(argc!=3&&id<0&&!apply)return std::fprintf(stderr,"sky_mixing input.near output.near [closure | {fair|trade|ice|closed|open|storm|towers} replacement.sky]\n"),2;
  FILE* in=std::fopen(argv[1],"rb");if(!in)return std::perror(argv[1]),1;
  NearHead h{};
  require(std::fread(&h,sizeof h,1,in)==1&&!std::memcmp(h.magic,"CWNEAR05",8));
  require(h.kinds==9&&h.weather==1024&&(apply||id>=0||(h.kind[8].n==512&&h.kind[8].m==28))&&h.map>0&&h.map<(1LL<<30));
  require(h.bytes==h.map+6LL*h.weather*h.weather*int64_t(sizeof(NearPlace)));
  std::vector<uint8_t> data(h.bytes);std::rewind(in);
  require(std::fread(data.data(),1,data.size(),in)==data.size()&&std::fgetc(in)==EOF);
  std::fclose(in);check(h,data.data(),apply||id>=0);
  if(apply)finish(h,data.data());
  else if(id>=0)replace(h,data,id,argv[4]);
  else mix(h,data);
  std::memcpy(data.data(),&h,sizeof h);
  FILE* out=std::fopen(argv[2],"wbx");if(!out)return std::perror(argv[2]),1;
  const bool written=std::fwrite(data.data(),1,data.size(),out)==data.size();
  if(std::fclose(out)||!written){std::remove(argv[2]);return std::perror(argv[2]),1;}
  return 0;
}catch(const std::exception& e){return std::fprintf(stderr,"%s\n",e.what()),1;}
