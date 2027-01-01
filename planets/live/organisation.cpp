// Subcloud organisation on the forecast grid. A conserved fractional area
// represents saturated updrafts within a boundary layer. The source of
// the circulation is the forecast wind, the trapping inversion and the
// horizontal gradient of rain-cooled air. No camera or sampling scale.
#include "../simulate/near_sky.hpp"
#include "../state/sphere.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>
namespace {
using namespace cw;
constexpr double radius=10007790.;
float cap(float a){return std::clamp(a,0.f,1.f);}
float ramp(float v){const float a=cap(v);return a*a*(3.f-2.f*a);}
uint8_t code(float v){return uint8_t(std::clamp(std::lround(v),0l,255l));}
enum {Trade,Fair,Streets,Towers,Storm,Closed,Open,Layer,Ice,None=15};
struct Wind {V3 p,u,du;};
struct Edge {int j;float flow,face,along;};
struct Column {
  Edge e[4];
  float inv,depth,shear,precip,cover;
};
struct Air {float wet,cold;};
struct Circulation {
  const int n,count;
  const std::vector<NearPlace>& field;
  std::vector<Column> data;
  std::vector<Air> air,next;
  std::vector<float> filtered,pressure,edges;
  explicit Circulation(int n,const std::vector<NearPlace>& f):
    n(n),count(6*n*n),field(f),data(count),air(count),next(count),
    filtered(count),pressure(count),edges(size_t(count)*4){}
  Cell address(int i)const{return {i/n/n,i%n,i/n%n};}
  int neighbour(Cell c,int d)const{
    if(d<2)c.x+=d?1:-1;else c.y+=d==3?1:-1;
    c=wrap(n,c);
    return int((c.face*n+c.y)*n+c.x);
  }
  static constexpr float step=150.f;
  void prepare(){
    std::vector<Wind> wind(count);
    #pragma omp parallel for schedule(static)
    for(int i=0;i<count;i++){
      const auto& d=field[i];const V3 p=cell_direction(n,address(i));
      const V3 east=unit(cross(V3{0,0,1},p)),north=cross(p,east);
      V3 u=(east*d.wind[0]+north*d.wind[1])*.5;
      V3 v=(east*d.wind[2]+north*d.wind[3])*.5;
      wind[i]={p,u,v-u};
    }
    #pragma omp parallel for schedule(static)
    for(int i=0;i<count;i++){
      const auto c=address(i);
      auto& m=data[i];const auto& a=wind[i];
      V3 p[4];
      for(int q=0;q<4;q++)p[q]=direction(c.face,2.*(c.x+(q&1))/n-1.,2.*(c.y+(q>>1))/n-1.);
      const double area=.5*length(cross(p[3]-p[0],p[2]-p[1]))*radius*radius;
      m.inv=float(1.e6/area);

      for(int q=0;q<4;++q){
        const int j=neighbour(c,q);
        const auto& b=wind[j];
        const int from=q<2?q:2*(q-2),to=from+(q<2?2:1);
        V3 normal=unit(cross(p[from],p[to]));
        if(dot(normal,b.p-a.p)<0)normal=normal*(-1.);
        const double width=length(p[to]-p[from])*radius;
        const double mps=.5*dot(a.u+b.u,normal);
        const float face=float(step*width*1.e-6);
        const V3 gust=(a.u+b.u)*.32+(a.du+b.du)*.18;
        // Longer updraft rows align with the wind in the mixing layer.
        const float carry=float(dot(gust,normal)*dot(gust,normal))/(9.f+float(dot(gust,gust)));
        m.e[q]={j,float(mps),face,carry};

      }
      const NearPlace& d=field[i];
      m.shear=cap(float(length(a.du))*(1.f/15));
      m.cover=d.cover/255.f;
      m.depth=std::clamp(d.stretch/64.f,.5f,1.65f);
      m.precip=cap(.4f*d.high_cover/255.f+.52f*ramp((m.depth-.83f)*2.1f)+.28f*m.cover);
      air[i]={m.cover,0.f};
    }
  }
  // Two neighbouring columns always share one edge flux. Thermal
  // differences drive the moist part toward convergence. Evaporation
  // of rain makes a pressure excess which spreads away from the core.
  void advance(float strength){
    #pragma omp parallel for schedule(static)
    for(int i=0;i<count;i++){
      auto& a=air[i];const auto& c=data[i];
      const float rain=c.precip*ramp((a.wet-.38f)*1.8f);
      const float poolTime=2750.f+3500.f*c.precip+1530.f*c.shear;
      a.cold+=step*(rain-a.cold)/poolTime;
      pressure[i]=strength*(a.cold*(.51f+.62f*c.precip)-(1.01f+.31f*c.cover-.33f*c.shear)*a.wet);
    }
    // A pressure perturbation is shared across the updraft radius.
    for(int j=0;j<24;j++){
      #pragma omp parallel for schedule(static)
      for(int i=0;i<count;i++){
        const auto& c=data[i];const float a=pressure[i];
        float f=a;
        for(auto& e:c.e)f+=(.032f+.289f*e.along)*std::min(1.f,c.inv/data[e.j].inv)*(pressure[e.j]-a);
        filtered[i]=f;
      }
      filtered.swap(pressure);
    }
    #pragma omp parallel for schedule(static)
    for(int i=0;i<count;i++){
      const auto& m=data[i];auto& a=air[i];
      float q=a.wet;
      float airFlux=0.f,cooling=0.f;
      for(int k=0;k<4;k++){
        const auto& e=m.e[k];const float b=air[e.j].wet;
        // A damped edge velocity retains the momentum of a spreading pool.
        float& u=edges[size_t(i)*4+k];
        u=.89f*u+.11f*(pressure[i]-pressure[e.j]);
        const float speed=std::clamp(.80f*e.flow+u,-11.f,11.f);
        // Only a dry downdraft and a saturated updraft can exchange places.
        // This is a conservative two-constituent flux.
        float flux=speed*(speed>0.f?a.wet*(1.f-b):b*(1.f-a.wet));
        const float mix=1.45f+.55f*(m.shear+data[e.j].shear)+3.6f*e.along;
        // A pool follows the wind, instead of leaving a cold spot
        // fixed at yesterday's rain. Bound its upwind Courant number.
        const float incoming=e.face*m.inv*std::max(0.f,-e.flow-.33f*u);
        airFlux+=incoming;
        cooling+=incoming*(air[e.j].cold-a.cold);
        q-=e.face*m.inv*(flux+mix*(a.wet-b));
      }
      next[i]={q,a.cold+cooling/std::max(airFlux,1.f)};
    }
    next.swap(air);
  }
  // Finite mixing time over the width of the converging air streams.
  // Exchange area across each shared edge with one metric on both faces.
  void exchange(int countSteps){
    for(int t=0;t<countSteps;t++){
      #pragma omp parallel for schedule(static)
      for(int i=0;i<count;i++){
        const auto& m=data[i];Air a=air[i];const auto& here=air[i];
        for(auto& e:m.e){
          const float w=.105f*std::min(1.f,m.inv/data[e.j].inv);
          a.wet+=w*(air[e.j].wet-here.wet);
          a.cold+=w*(air[e.j].cold-here.cold);
        }
        next[i]=a;
      }
      next.swap(air);
    }
  }
  double mass()const{
    double s=0.;
    for(int i=0;i<count;i++){
      const float w=air[i].wet;
      if(!(w>=-1.e-6f&&w<=1.000001f))throw std::runtime_error("unbounded flux");
      s+=w/data[i].inv;
    }
    return s;
  }
  NearPlace place(int i)const{
    const auto& m=data[i];const auto& a=air[i];auto p=field[i];
    int kind=p.kind&15;
    const float w=cap(a.wet);
    const float open=cap(a.cold*1.35f+.33f*m.shear+.4f*ramp((m.depth-.84f)*2));
    int k=kind;
    if(w<.002f)k=None;
    else if(kind==None)k=Fair;
    if(k==Trade||k==Fair||k==Open||k==Closed||k==Streets){
      if(w>.28f){
        if(kind!=Open&&kind!=Closed)k=open>.34f?Open:Closed;
      }else if(w<.12f&&kind!=Streets)k=Fair;
    }
    p.kind=uint8_t((p.kind&240)|k);
    p.cover=code(255.f*w);
    // The local lifting condensation level falls where moisture collects.
    const float gain=w-m.cover;
    p.base=std::max<uint8_t>(2,code(float(p.base)-8.f*gain));
    p.stretch=code(64.f*std::clamp(m.depth+.59f*gain,.52f,1.76f));
    return p;
  }
};
}
int main(int argc,char** argv){
  if(argc!=5)return std::fprintf(stderr,"organisation input.near cells.map steps seconds\n"),2;
  char *end=nullptr;
  const long steps=std::strtol(argv[3],&end,10);
  if(*end||steps<=0||steps>100000)return 2;
  const float seconds=std::strtof(argv[4],&end);
  if(*end||!(seconds>0.f && seconds<=3600.f))return 2;
  std::ifstream in(argv[1],std::ios::binary);
  NearHead h;
  if(!in.read(reinterpret_cast<char*>(&h),sizeof h)||std::memcmp(h.magic,"CWNEAR05",8)||
     h.weather!=1024||h.map<=int64_t(sizeof h)||h.map>(1LL<<30)||
     h.bytes!=h.map+int64_t(sizeof(NearPlace))*6*h.weather*h.weather)
    throw std::runtime_error("invalid reference sky");
  std::vector<NearPlace> deck(6*h.weather*h.weather),out(deck.size());
  in.seekg(h.map);
  if(!in.read(reinterpret_cast<char*>(deck.data()),deck.size()*sizeof(NearPlace))||in.peek()!=EOF)
    throw std::runtime_error("incomplete inputs");
  Circulation sim(h.weather,deck);sim.prepare();
  const double before=sim.mass();
  for(int t=0;t<steps;t++)sim.advance(seconds);
  sim.exchange(8);
  const double delta=sim.mass()/before-1;
  std::printf("saturated area %.1f km2, relative error %.9g\n",before,delta);
  if(std::abs(delta)>1.e-5)throw std::runtime_error("bad area balance");
  #pragma omp parallel for schedule(static)
  for(int i=0;i<sim.count;i++)out[i]=sim.place(i);
  std::ofstream result(argv[2],std::ios::binary);
  if(!result.write(reinterpret_cast<char*>(out.data()),out.size()*sizeof(NearPlace))||!result.flush())
    throw std::runtime_error("failed to write sky map");
}
