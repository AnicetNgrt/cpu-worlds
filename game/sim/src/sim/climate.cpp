// Coarse fluid solve shared by every pilot, in the rotating planetary frame.
// m/s winds, km geometry, K temperature perturbation, kg/kg normalized by a
// reference mixing ratio for each deck. This is a reduced cloud model.
#include "../core.h"
#include "../render/world-state.hpp"
#include "../render/fields.hpp"
#include "../render/rainfall.hpp"
#include "../render/solar-drive.hpp"
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <memory>
#include <utility>
#include <numeric>
#include <omp.h>
#include <immintrin.h>
#include <unistd.h>
namespace sim {
using atmosphere::Shape;
using std::vector;
using std::min;
using std::max;
constexpr float pi=3.14159265358979f;
inline float clamp(float x,float a=0,float b=1){return min(max(x,a),b);}
inline float sq(float x){return x*x;}
inline float sat(float x){x=clamp(x);return x*x*(3-2*x);}
inline float blur(float x){float q=1+.2f*x*x;return 1/(q*q*q*q*q);}
inline float lerp(float a,float b,float t){return a+t*(b-a);}
inline Vec operator+(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec operator*(Vec a,float x){return {a.x*x,a.y*x,a.z*x};}
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec unit(Vec a){return a*(1/std::sqrt(dot(a,a)));}
const Vec pole=unit(ringNormal),center=unit({-.512852086f,.260681562f,-.817941233f});
const Vec sx=unit(cross(pole,center)),sy=cross(center,sx),sun=unit({-.82f,.34f,-.085f});
float hash(int x,int y,int z,int seed){
    uint32_t v=uint32_t(x)*73856093u ^ uint32_t(y)*19349663u ^ uint32_t(z)*83492791u ^ uint32_t(seed)*5381917u;
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return int32_t(v)*(1.f/2147483648.f);
}
float noise(Vec n,float scale,int seed){
    n=n*scale;
    int x=int(floorf(n.x)),y=int(floorf(n.y)),z=int(floorf(n.z));
    float a=sat(n.x-x),b=sat(n.y-y),c=sat(n.z-z);
    auto row=[&](int j,int k){return lerp(hash(x,j,k,seed),hash(x+1,j,k,seed),a);};
    return lerp(lerp(row(y,z),row(y+1,z),b),lerp(row(y,z+1),row(y+1,z+1),b),c);
}
#include "jets.hpp"
#include "filaments.hpp"
#include "parcel.hpp"
#include "belts.hpp"
struct Cell{
    // Momentum, thermal anomaly, vapor, condensate, color tracer and charge.
    float u,v,w,t,q,c,a,e;
};
inline Cell mix(Cell a,Cell b,float f){
    return {lerp(a.u,b.u,f),lerp(a.v,b.v,f),lerp(a.w,b.w,f),lerp(a.t,b.t,f),
        lerp(a.q,b.q,f),lerp(a.c,b.c,f),lerp(a.a,b.a,f),lerp(a.e,b.e,f)};
}
struct Site {
    Vec normal;
    float dx,dy,coriolis,thermal,sunlight,height,water;
    float zonal,meridional,moisture,plume,cap,storm,dye,shadowX,shadowY,open,belt;
};
struct Forcing {
    float q,cloud,thermal,up;
};
struct Boundary {
    float energy=0,humidity=0,rain=0,lift=0;
};
struct Grid {
    Shape s;
    int id,seed;
    bool giant,patch;
    float R,dz;
    vector<Site> grid;
    vector<Cell> state,next;
    vector<Forcing> source;
    vector<Boundary> layer;
    std::shared_ptr<Jets> jets;
    std::shared_ptr<Filaments> plumes;
    std::shared_ptr<MaterialFlow> stretch;
    vector<Jets::Link> links;
    vector<Jets::SiteValue> circulation;
    vector<Jets::Sample> returnFlow;
    vector<float> pressure,advected,divergence,shadow;
    uint64_t steps=0;
    Grid(int id,Shape spec,bool local=false):s(spec),id(id),seed(1213+id*173),
        giant(id==1),patch(local),R(world[id].radius*1000),dz((s.z1-s.z0)/(s.d-1)),
        grid(s.plane()),state(s.size()),next(s.size()),source(s.size()),
        layer(s.plane()),pressure(s.size()),advected(s.size()),divergence(s.size()),shadow(s.size()){
        initialize();
    }
    int cell(int x,int y,int z=0)const{return x+s.stride()*y+s.plane()*z;}
    int west(int x)const{return x?x-1:patch?0:s.w-1;}
    int east(int x)const{return x==s.w-1?(patch?x:0):x+1;}
    Site geography(int x,int y)const{
        float lng=(float(x)/s.w-.5f)*2*pi,lat=(float(y)/(s.h-1)-.5f)*pi;
        float cl=cosf(lat),sl=sinf(lat),co=cosf(lng),si=sinf(lng);
        Vec n={si*cl,sl,co*cl};
        Vec eastward={co,0,-si},northward=cross(n,eastward);
        float dx=2*pi*R*max(.058f,cl)/s.w,dy=pi*R/(s.h-1);
        if(patch){
            dx=7600.f/(s.w-1);dy=5400.f/(s.h-1);
            float a=(x*dx-3800.f)/R,b=(y*dy-2700.f)/R;
            n=unit(center*sqrtf(1-a*a-b*b)+sx*a+sy*b);
            eastward=sx;northward=sy;
        }
        float latitude=giant?dot(n,pole):n.y;
        // The rotating star must not also be baked into the equilibrium.
        float sunlight=ephemeris::enabled()?0.f:dot(n,sun);
        float a=noise(n,4.52f,seed),b=noise(n,11.3f,seed+1);
        float c=noise(n+Vec{b,a,b}*.033f,27.7f,seed+2);
        float heat,rock=0,water=0,wind,meridional,moist,cap,plume,storm=0,dye,open=0,belt=0;
        if(giant){
            float qx=R*dot(n,sx)/1820.f,qy=R*dot(n,sy)/1090.f;
            float q=sqrtf(qx*qx+qy*qy+max(0.f,-dot(n,center))*12);
            float front=blur((q-1.10f)*7.4f),inside=sat((1.12f-q)/.21f);
            float mid=blur((q-.63f)*6.5f),eye=sat((.47f-q)/.31f);
            const float twist=atan2f(qy,qx)+6.7f/(1+q*q);
            const Vec z={cosf(twist)*q,sinf(twist)*q,b*.6f};
            float eddy=noise(z,5.1f,seed+3);
            float filament=noise(z+Vec{eddy,.63f*eddy,.7f*c}*.051f,12.41f,seed+4);
            float shield=sat((2.31f-q)/1.33f);
            float jets=latitude+.0198f*b+.0114f*c+.0081f*eddy*shield;
            float stream=.75f*sinf(jets*40)+.31f*sinf(jets*87)+.28f*sinf(jets*131);
            float belts=.47f*sinf(jets*38)+.27f*sinf(jets*70)+.17f*sinf(jets*177);
            float filamentHeat=shield*(1.72f*eddy+1.12f*filament);
            float swirl=255.f*shield/(1.f+sq(q));
            Vec wind3=cross(pole,n)*(stream*126.f*(1-shield))+
                (sx*(-qy)+sy*(qx*.69f))*swirl;
            wind=dot(wind3,eastward)+13.1f*c;
            meridional=dot(wind3,northward)+11.f*b;
            open=sat((.38f-q+.028f*eddy)/.21f);
            storm=front+.68f*mid+.32f*inside;
            heat=.35f+1.65f*inside+1.6f*front+1.21f*mid+.81f*a+.62f*c;
            belt=clamp(.45f+belts+.26f*c+.16f*b);
            cap=lerp(49.f,134.f,belt)+9*c;
            cap=lerp(cap,164.f+14*eddy+7*filament,front);
            cap=lerp(cap,49.f+30*mid-88*eye+39*eddy+23*filament,inside);
            heat+=filamentHeat;
            moist=clamp(.47f+.25f*belt+.22f*front+.10f*eddy+.07f*c,.1f,.96f);
            plume=clamp(.27f+.32f*front+.17f*mid+.21f*c+.12f*b+.15f*eddy,0,1);
            dye=clamp(.22f+.61f*belt+.19f*front+.18f*c+.08f*eddy-.13f*inside+.17f*filamentHeat);
        }else{
            // The very same analytic bed as terrain intersections and contact.
            peri::geo::Frame ground;
            ground.init(id,n.x*R*.001,n.y*R*.001,n.z*R*.001);
            rock=ground.level*.001f;
            water=id==0&&ground.raw<0?1:0;
            const float zonal=sinf(latitude*12.f+1.41f*a);
            float spin=2.41f*noise(n,7,seed+9);
            wind=23.f*zonal+12.f*c+10.f*sinf(spin);
            meridional=14.f*a+5.f*b-9.f*sinf(latitude*7.f);
            heat=1.97f*sunlight+1.1f*a+1.2f*c-.24f*(rock-8)+
                (id==3?3.5f*sat(.45f+(8.3f-rock)*.66f):0);
            float front=1-std::min(1.f,std::abs(.9f*b+.46f*c));
            moist=.37f+.37f*a+.31f*b+.38f*c+.25f*water+.1f*front;
            if(id==3)moist=.20f+.15f*heat+.32f*b+.2f*c;
            if(id==4)moist+=.09f;
            moist=clamp(moist,.035f,.97f);
            plume=clamp(.14f+.26f*heat+.32f*a+.32f*b+.27f*c);
            cap=(id==3?16.1f:14.8f)+5.f*moist+5.4f*plume+1.2f*c;
            dye=clamp(.48f+.28f*water+.16f*heat+.24f*a);
            if(id==0){
                // Coarse-grid boundary conditions for Pelagos. The same convergent
                // rainfall and shelf transport used by the near and orbital materials
                // drive moisture, temperature and aerosol source terms here.
                const auto climate=peri::geo::climate::annual().at(x,y,s.w,s.h);
                float humidity=climate.rain*.49f+climate.convergence*.71f-.09f;
                float humidityAnomaly=humidity-.48f;
                float evaporation=water*sat((climate.temperature-.22f)*1.61f);
                moist=clamp(.731f*moist+.321f*humidity+.091f*evaporation,.038f,.978f);
                heat+=.94f*(climate.temperature-.6f)+.23f*evaporation-.191f*humidityAnomaly;
                plume=clamp(plume+.293f*humidityAnomaly+.17f*evaporation);
                dye=clamp(dye+.274f*(climate.sediment-.12f)+.096f*humidityAnomaly);
                float lat=std::abs(latitude);
                wind+=16.8f*(2*sat((lat-.39f)*4.56f)-1.f)-18.f*sat((lat-.874f)*7.4f);
                meridional+=std::copysign(1.f,latitude)*(-3.23f+6.6f*sat((lat-.341f)*4.1f)-6.3f*sat((lat-.791f)*7.6f));
                // A surface pressure minimum drives a tangential wind around this
                // warm basin. At this spacing the inner eyewall is below resolution.
                Vec axis=unit({-.83902f,-.178f,-.51415f});
                float radial=sqrtf(max(0.f,2-2*dot(n,axis)));
                float low=1.f/(1.f+sq(8.63f*radial));
                float energy=low*sat((.394f-radial)*5.7f);
                float speed=-887.f*energy;
                Vec circulation=cross(axis,n)*speed;
                wind+=dot(circulation,eastward);
                meridional+=dot(circulation,northward);
                float ring=energy*sat(radial*19.f);
                moist=clamp(moist+.264f*ring,.036f,.99f);
                heat+=1.46f*energy;
                plume=clamp(plume+.373f*ring);
                cap=14.01f+5.33f*moist+5.64f*plume+1.82f*c+2.54f*ring;
            }
        }
        float dp=max(.17f,sunlight);
        return {n,dx,dy,(giant?.00035f:.0001458f)*latitude,heat,sunlight,rock,water,
                wind,meridional,moist,plume,cap,storm,dye,
                dot(sun,eastward)*dz/(dx*dp),dot(sun,northward)*dz/(dy*dp),open,belt};
    }
    void initialize(){
        #pragma omp parallel for schedule(static)
        for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
            int xy=cell(x,y);
            auto& g=grid[xy];
            g=geography(x,y);
            for(int k=0;k<s.d;k++){
                const float h=s.z0+k*dz;
                const float z=float(k)/(s.d-1);
                const Vec q=g.normal+Vec{.016f,-.0121f,.0072f}*z;
                const float conv=noise(q,giant?97.f:47.f,seed+31);
                const float edge=noise(q,giant?236.f:94.f,seed+14);
                const float lift=conv+.5f*edge;
                float above=h-g.height,hot=1-z;
                float layer;
                if(giant){
                    const float lid=g.cap+12.f*conv+6.6f*edge;
                    const float ammonia=sat((lid-h+10)/34);
                    const float base=sat((h-lid+88)/33);
                    const float lower=sat((16-h+24*lift-61*g.open)/41);
                    const float steam=sat((-33-h)/38);
                    layer=clamp(ammonia*base*(.67f+.23f*conv+.15f*edge)+.69f*lower+steam);
                    // Subsiding air in the vortex lowers the local cloud deck.
                    layer*=1-.99f*g.open*sat((h+46)/32);
                }else{
                    const float floor=(id==3?0.f:1.75f)+.55f*edge;
                    const float zeta=(h-14)/6.f;
                    float sheet=sat((g.cap-h+lift*2.9f)/3.45f)*sat((above-floor)/2.75f);
                    layer=sheet*sat((g.moisture+.34f*conv+.15f*edge-.27f-.08f*zeta)*1.66f);
                    if(id==3)layer=clamp(layer+g.plume*blur((above-6)*.19f)*.38f);
                }
                float t=g.thermal*(.42f+.58f*hot)+1.35f*lift;
                float saturation=clamp(.49f+.24f*hot+.022f*t,.16f,.92f);
                float humidity=lerp(g.moisture*.82f,saturation,clamp(layer*3));
                float uz=(giant?3.7f:.72f)*(g.plume-.28f+conv*.49f)*sinf(z*pi);
                const int ix=xy+k*s.plane();
                source[ix]={humidity,layer,t,uz};
                state[ix]={g.zonal*(.65f+.55f*z)+2*edge,g.meridional+conv*3,uz,t,humidity,layer,g.dye,0};
            }
        }
        ghost(state);
    }
    void ghost(vector<Cell>& a){
        for(int k=0;k<s.d;k++)for(int y=0;y<s.h;y++)
            a[cell(s.w,y,k)]=a[cell(patch?s.w-1:0,y,k)];
    }
    template<class T,class Blend>T interpolate(const vector<T>& values,float x,float y,float z,Blend blend)const{
        if(!patch){
            if(x<0)x+=s.w;
            else if(x>=s.w)x-=s.w;
        }
        x=clamp(x,0,patch?s.w-1.f:s.w-.000031f);
        y=clamp(y,0,s.h-1.f);
        z=clamp(z,0,s.d-1.f);
        const int i=int(x),j=min(int(y),s.h-2),k=min(int(z),s.d-2);
        const int idx=cell(i,j,k);
        const float tx=x-i,ty=y-j,tz=z-k;
        auto pair=[&](int a){return blend(values[a],values[a+1],tx);};
        auto face=[&](int a){return blend(pair(a),pair(a+s.stride()),ty);};
        return blend(face(idx),face(idx+s.plane()),tz);
    }
    #include "decks.hpp"
    void connect(const std::shared_ptr<Jets>& flow){
        assert(giant);
        jets=flow;
        links.resize(s.plane());circulation.resize(s.plane());
        #pragma omp parallel for schedule(static)
        for(int j=0;j<s.h;++j)for(int i=0;i<s.w;++i){
            const int z=cell(i,j);
            links[z]=jets->map(grid[z].normal,patch);
        }
        // The global grid feeds upper-layer PV. Feedback is evaluated once,
        // never twice where the nested eyewall overlaps the globe.
        if(!patch){
            returnFlow.resize(Jets::count);
            #pragma omp parallel for schedule(static)
            for(int j=0;j<Jets::h;++j)for(int i=0;i<Jets::w;++i){
                auto n=jets->normal(i,j);
                float x=(.5f+atan2f(n.x,n.z)*(.5f/pi))*s.w;
                float y=(.5f+asinf(clamp(n.y,-1,1))/pi)*(s.h-1);
                int a=int(x)%s.w,b=min(s.h-2,int(y));
                returnFlow[i+j*Jets::w]={a,b,x-floorf(x),y-b};
            }
        }
    }
    void exchange(){
        if(!giant||patch||!jets)return;
        // A broad rising column drives horizontal convergence below the
        // ammonia deck. Use resolved vertical velocity and the lower reservoir.
        vector<float> heat(s.plane());
        #pragma omp parallel for schedule(static)
        for(int j=0;j<s.h;++j){
            for(int i=0;i<s.w;++i){
                int z=cell(i,j);
                float up=0;
                for(int k=11;k<=16;k++){
                    auto& c=state[z+k*s.plane()];
                    up+=c.w*(.14f+c.c);
                }
                heat[z]=clamp(layer[z].lift-.34f*layer[z].rain+.123f*up,-2,2);
            }
            heat[cell(s.w,j)]=heat[cell(0,j)];
        }
        #pragma omp parallel for schedule(static)
        for(int k=0;k<Jets::count;++k){
            const auto m=returnFlow[k];
            int a=cell(m.i,m.j),b=a+s.stride();
            jets->convective[k]=lerp(lerp(heat[a],heat[a+1],m.fx),lerp(heat[b],heat[b+1],m.fx),m.fy);
        }
        jets->subside();
        jets->advance(256.f);
        jets->invert();
    }
    void couple(bool initial){
        if(!jets)return;
        #pragma omp parallel for schedule(static)
        for(int j=0;j<s.h;++j)for(int i=0;i<s.w;++i){
            int xy=cell(i,j);
            auto m=jets->sample(links[xy]);
            const auto& g=grid[xy];
            // Project the tracer back to the same body coordinates in both
            // grids. 'fold' now stores displacement relative to equilibrium.
            float pigment=clamp(.48f+1.69f*(m.fold-.48f)+.173f*m.spin);
            m.fold=links[xy].weight*(pigment-g.belt);
            circulation[xy]=m;
            if(initial)for(int k=0;k<s.d;++k){
                float h=s.z0+k*dz;
                float top=sat((h+50.f)/85.f)*sat((216.f-h)/38.f);
                float zsrc=clamp(k-top*(76*m.fold+12*m.spin)/dz,0,s.d-1.f);
                int a=min(int(zsrc),s.d-2);
                const auto& lo=source[xy+a*s.plane()];
                const auto& hi=source[xy+(a+1)*s.plane()];
                auto& c=state[xy+k*s.plane()];
                c.c=lerp(lo.cloud,hi.cloud,zsrc-a);
                c.a=clamp(g.dye+.67f*m.fold+.12f*m.spin);
                c.u=clamp(c.u+1.15f*m.u,-245,245);
                c.v=clamp(c.v+1.15f*m.v,-198,198);
            }
        }
        if(initial)ghost(state);
    }
    void fluxes(float dt){
        const insolation::Drive lamp(id,double(steps)+.5);
        // A damped lower reservoir interacts with the three-dimensional
        // solution. Anvil shading cuts heating. Rain replenishes moisture and
        // drags air down. Convective towers draw from both reservoirs.
        // The large-scale wave forcing is identical on overlapping grids.
        const float t=float(std::fmod(double(steps)*dt,86400.*120.))/3600.f;
        const float speed=giant?1.27f:.89f;
        #pragma omp parallel for schedule(static)
        for(int j=0;j<s.h;++j)for(int i=0;i<s.w;i++){
            int xy=cell(i,j);
            const auto& g=grid[xy];
            const Vec n=g.normal;
            float cloud=0,rain=0,up=0;
            for(int k=0;k<s.d;k++){
                const Cell& c=state[xy+s.plane()*k];
                if(giant&&s.z0+k*dz<28.f)continue;
                cloud+=c.c;
                rain+=max(0.f,c.c-.44f);
                up+=max(0.f,c.w)*c.c;
            }
            auto& b=layer[xy];
            float optical=clamp(cloud*dz*(giant?.035f:.18f));
            float rainRate=clamp(rain*dz*(giant?.088f:.47f));
            b.rain=lerp(b.rain,rainRate,dt/(giant?2700.f:1560.f));
            float wave=.87f*sinf(31*n.x+15*n.z+7*n.y-t*speed*.79f)
                      +.74f*sinf(18*n.z-31*n.y+t*speed*1.52f)
                      +.45f*sinf(53*n.x+34*n.y-23*n.z+t*speed*2.7f);
            if(decks){
                // Convergence and moisture from the prognostic rotating
                // layer replace the three standing modes on this planet.
                const auto& z=decks->vents[xy];
                wave=clamp(1.46f*z.top+.53f*z.omega+.88f*(z.wet-.5f)+
                    .453f*circulation[xy].spin+.31f*circulation[xy].fold,-1.7f,1.7f);
            }
            float shortwave=max(g.sunlight,0.f)*(1-optical)*1.44f;
            if(lamp.active){
                // The prognostic boundary energy supplies the lag. Its
                // cloud loading is from the current fluid state itself.
                float albedo=id==0?.219f-.142f*g.water:id==1?.47f:id==3?.257f:.665f;
                auto q=lamp.partition(n,.71f*optical,albedo);
                shortwave=1.44f*(q.ground+q.upper);
            }
            float heat=1.08f*wave+g.plume-.6f+
                shortwave-1.42f*b.rain-.064f*up;
            b.energy=clamp(lerp(b.energy,heat,dt/(giant?4100.f:1920.f)),-3,3);
            float evaporation=wave*.13f+g.water*.091f+.13f*b.rain-.043f*optical+.018f*b.energy;
            b.humidity=clamp(lerp(b.humidity,evaporation,dt/(giant?3250.f:1470.f)),-.25f,.25f);
            b.lift=clamp(.65f*b.energy+1.23f*b.humidity-.36f*b.rain+.25f*wave,-1.8f,1.8f);
        }
    }
    void evolve(float dt){
        fluxes(dt);
        const int row=s.stride(),plane=s.plane();
        const float iz=1/(dz*1000),tau=giant?5100.f:2300.f;
        const float mixRate=1-std::exp(-dt/tau);
        // Backtrace the transported quantities. The buoyancy source is
        // evaluated on the transported parcel, then pressure projects the
        // provisional velocity in the anisotropic cell metric.
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            int xy=cell(i,j),index=xy+k*plane;
            const auto& g=grid[xy];
            const auto& old=state[index];
            const auto& bnd=layer[xy];
            const auto eddy=jets?circulation[xy]:Jets::SiteValue{};
            auto force=source[index];
            const float dx=dt/(g.dx*1000),dy=dt/(g.dy*1000);
            auto v=interpolate(state,i-old.u*dx,j-old.v*dy,k-old.w*dt*iz,mix);
            float z=float(k)/(s.d-1),h=s.z0+k*dz;
            float weather=giant?sat((h+60.f)/84.f)*sat((208.f-h)/61.f):
                sat((h-g.height)/3.f)*sat((s.z1-3.f-h)/9.f);
            float plume=weather*(.58f+.62f*g.plume)*bnd.lift;
            float displacement=weather*(76.f*eddy.fold+12.f*eddy.spin);
            float zsrc=clamp(k-(plume*(giant?18.f:3.1f)+displacement)/dz,0,s.d-1.f);
            int ksrc=min(int(zsrc),s.d-2);
            force.cloud=clamp(lerp(source[xy+ksrc*plane].cloud,source[xy+(ksrc+1)*plane].cloud,zsrc-ksrc)
                +weather*(bnd.humidity+.067f*plume));
            force.up+=plume*(giant?2.45f:1.04f);
            force.thermal+=bnd.energy*(1.15f-.84f*z);
            force.up+=weather*(eddy.spin*.64f+eddy.fold*.57f);
            force.thermal+=weather*(1.26f*eddy.spin-.73f*eddy.fold);
            // Taper vapor feeding above the tropopause. No persistent
            // artificial layer at the last simulated cell.
            force.q=clamp(force.q+weather*(bnd.humidity+.135f*eddy.fold)-.25f*sat((z-.68f)/.22f)-.38f*g.open);
            force.up-=3.9f*weather*g.open;
            force.cloud*=1-g.open*sat((h+53)/38);
            float equilibrium=g.zonal*(.65f+.55f*z)+1.15f*eddy.u,up0=v.w;
            float u=v.u-equilibrium,b=v.v-(g.meridional+1.15f*eddy.v);
            const float rot=g.coriolis*dt;
            v.u=clamp(v.u+(b*rot-u*mixRate),-245.f,245.f);
            v.v=clamp(v.v-(u*rot+b*mixRate),-198.f,198.f);
            v.t=lerp(v.t,force.thermal,mixRate*1.6f)-up0*dt*(giant?.00035f:.0018f);
            float heat=clamp(v.t-.65f*force.thermal,-6,6);
            const float buoy=(giant?.0044f:.0031f)*heat-.002f*(v.c-force.cloud);
            v.w=clamp(v.w+(force.up-v.w)*(dt/(giant?650.f:440.f))+dt*buoy,-18,18);
            // Exchange mass between vapor and condensate. Positive latent
            // heating accompanies condensation. Source and precipitation
            // are separate open-boundary terms in this reduced model.
            const float satQ=clamp(.49f+.24f*(1-z)+.022f*v.t,.16f,.92f);
            v.q=lerp(v.q,force.q,mixRate*2);
            const float phase=decks?0.f:clamp((v.q-satQ)*(dt/265.f),-v.c,min(v.q,1.15f-v.c));
            v.q=clamp(v.q-phase,0,1.2f);
            v.c=clamp(lerp(v.c+phase,force.cloud,mixRate*1.4f)-max(0.f,v.c-.82f)*dt/1890.f,0,1.15f);
            v.t=clamp(v.t+phase*5.2f,-11,11);
            v.a=clamp(lerp(v.a,g.dye+.13f*plume+.67f*eddy.fold+.12f*eddy.spin,mixRate*.61f)+dt*(v.q-.5f)*.000016f);
            v.e=clamp(v.e*(1-dt/1370.f)+max(0.f,v.w)*v.c*dt*.00028f,0,1);
            if(!k||k==s.d-1)v.w=0;
            if(!giant&&h<g.height){v.c=0;v.w=0;}
            next[index]=v;
        }
        ghost(next);
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            int xy=cell(i,j),index=xy+k*plane;
            const auto& g=grid[xy];
            int a=index-(j?row:0),b=index+(j+1<s.h?row:0);
            int down=index-(k?plane:0),up=index+(k+1<s.d?plane:0);
            float ix=.001f/g.dx,iy=.001f/g.dy;
            divergence[index]=.5f*((next[index+east(i)-i].u-next[index+west(i)-i].u)*ix+
                (next[b].v-next[a].v)*iy+(next[up].w-next[down].w)*iz);
            // Warm-start the Poisson solve but damp the null-space mode.
            pressure[index]*=.82f;
        }
        for(int iter=0;iter<8;iter++){
            #pragma omp parallel for collapse(2) schedule(static)
            for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
                int xy=cell(i,j),index=xy+k*plane;
                const auto& g=grid[xy];
                int a=index-(j?row:0),b=index+(j+1<s.h?row:0);
                int down=index-(k?plane:0),up=index+(k+1<s.d?plane:0);
                float wx=sq(.001f/g.dx),wy=sq(.001f/g.dy),wz=iz*iz;
                float sum=wx*(pressure[index+east(i)-i]+pressure[index+west(i)-i])+
                    wy*(pressure[b]+pressure[a])+wz*(pressure[up]+pressure[down]);
                advected[index]=lerp(pressure[index],(sum-divergence[index])*.5f/(wx+wy+wz),.76f);
            }
            pressure.swap(advected);
        }
        #pragma omp parallel for collapse(2) schedule(static)
        for(int k=0;k<s.d;k++)for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            int xy=cell(i,j),index=xy+k*plane;
            const auto& g=grid[xy];
            int a=index-(j?row:0),b=index+(j+1<s.h?row:0);
            int down=index-(k?plane:0),up=index+(k+1<s.d?plane:0);
            auto& v=next[index];
            v.u=clamp(v.u-.0005f*(pressure[index+east(i)-i]-pressure[index+west(i)-i])/g.dx,-245.f,245.f);
            v.v=clamp(v.v-.0005f*(pressure[b]-pressure[a])/g.dy,-198.f,198.f);
            if(k&&k+1<s.d&&(giant||s.z0+k*dz>=g.height))
                v.w=clamp(v.w-.5f*iz*(pressure[up]-pressure[down]),-18.f,18.f);
        }
        state.swap(next);
        ghost(state);
        ++steps;
    }
    #include "radiance.hpp"
    #include "characteristics.hpp"
    void pack(vector<uint32_t>& out,const Direct* direct=nullptr){
        // Lighting is instantaneous at the published endpoint, not the
        // earlier midpoint used for the finite-energy thermal update.
        if(ephemeris::enabled()){
            const insolation::Drive lamp(id,double(steps));
            #pragma omp parallel for schedule(static)
            for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
                auto& site=grid[cell(i,j)];
                float lon=(float(i)/s.w-.5f)*2*pi;
                Vec eastward=patch?sx:Vec{cosf(lon),0,-sinf(lon)};
                Vec northward=patch?sy:cross(site.normal,eastward);
                site.sunlight=lamp.main.cosine(site.normal);
                float dp=max(.17f,site.sunlight);
                site.shadowX=lamp.main.cosine(eastward)*dz/(site.dx*dp);
                site.shadowY=lamp.main.cosine(northward)*dz/(site.dy*dp);
            }
        }
        if(direct){longCast(*direct,out);return;}
        // Integrate light through the *upstream 3D cells* instead of a
        // depth-only shadow. This axis sweep is shared by every view.
        const int row=s.stride(),plane=s.plane();
        auto byte=[](float f){return uint32_t(clamp(f)*255+.5f);};
        for(int k=s.d-1;k>=0;k--){
            #pragma omp parallel for schedule(static)
            for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
                const auto& g=grid[cell(i,j)];
                int index=cell(i,j,k);
                const Cell& c=state[index];
                float above=1;
                if(k+1<s.d){
                    float x=i+g.shadowX,y=clamp(j+g.shadowY,0,s.h-1.f);
                    if(!patch){
                        if(x<0)x+=s.w;
                        if(x>=s.w)x-=s.w;
                    }
                    x=clamp(x,0,patch?s.w-1.f:s.w-.000031f);
                    int l=int(x),m=min(int(y),s.h-2);
                    float fx=x-l,fy=y-m;
                    int u=cell(l,m,k+1);
                    above=lerp(lerp(shadow[u],shadow[u+1],fx),lerp(shadow[u+row],shadow[u+row+1],fx),fy);
                }
                float liquid=clamp(c.c);
                float extinction=liquid*dz*(giant?.087f:id==3?.155f:.38f)/max(.17f,g.sunlight);
                float trans=std::exp(-extinction);
                shadow[index]=above*trans;
                // RMS compression gives thin clouds more representable density.
                float visibility=above*std::sqrt(trans);
                float heat=.5f+.056f*c.t+.016f*c.w+.18f*c.e;
                out[index+s.offset]=byte(std::sqrt(liquid))|(byte(visibility)<<8)|
                    (byte(pigment(index))<<16)|(byte(heat)<<24);
            }
            for(int j=0;j<s.h;j++){
                int dst=cell(s.w,j,k),src=cell(patch?s.w-1:0,j,k);
                shadow[dst]=shadow[src];out[dst+s.offset]=out[src+s.offset];
            }
        }
        (void)plane;
        scatter(out);
    }
    // Optional CLV4 boundary product. Preserve every optical word and
    // checkpoint field. Weight the first three physical levels above the
    // local solid surface so buried and high-altitude cells do not drive
    // the vegetation. The signed quantizer resolves light winds near zero.
    void winds(vector<uint32_t>& out)const{
        const int offset=atmosphere::windPlane(id);
        auto encode=[](float v,float base,float curve){
            float q=(std::sqrt(base*base+4.f*curve*(1024.f*std::abs(v)))-base)/(2.f*curve);
            int i=std::min(127,int(q+.5f));
            return uint32_t(128+(v<0?-i:i));
        };
        #pragma omp parallel for schedule(static)
        for(int j=0;j<s.h;j++){
            for(int i=0;i<s.w;i++){
                int pos=cell(i,j);
                int k=std::clamp(int(std::ceil((grid[pos].height-s.z0)/dz)),0,s.d-3);
                const auto& a=state[cell(i,j,k)];
                const auto& b=state[cell(i,j,k+1)];
                const auto& c=state[cell(i,j,k+2)];
                auto mean=[](float p,float q,float r){return .62f*p+.28f*q+.1f*r;};
                uint32_t u=encode(mean(a.u,b.u,c.u),128.f,15.f);
                uint32_t v=encode(mean(a.v,b.v,c.v),128.f,15.f);
                uint32_t w=encode(mean(a.w,b.w,c.w),19.f,1.f);
                uint32_t q=uint32_t(clamp(mean(a.q,b.q,c.q)*(1.f/1.21f))*255.f+.5f);
                out[offset+pos]=u|(v<<8)|(w<<16)|(q<<24);
            }
            out[offset+cell(s.w,j)]=out[offset+cell(0,j)];
        }
    }
    void verify()const{
        float high=0,low=+1.5f;
        for(auto& c:state){
            assert(std::isfinite(c.u+c.v+c.w+c.t+c.c+c.q+c.a+c.e));
            assert(c.c>=0&&c.c<=1.15f&&c.q>=0&&c.q<=1.21f&&std::abs(c.w)<18.1f);
            high=max(high,c.c);low=min(low,c.c);
        }
        assert(high-low>.05f);
    }
};
#include "gyres.hpp"
#include "checkpoint.hpp"
#include "cryosphere.hpp"
#include "waves.hpp"
#include "mantle.hpp"
#include "electrojet.hpp"
#include "rain-cycle.hpp"
#include "discharge.hpp"
}
int main(int argc,char** argv){
    using namespace sim;
    using namespace atmosphere;
    if(argc<2)return 2;
    int channel=std::atoi(argv[1]);
    if(channel!=0&&channel!=1)return 2;
    int frames=argc>2?std::atoi(argv[2]):0;
    int interval=argc>3?std::atoi(argv[3]):6400;
    int substeps=argc>4?std::atoi(argv[4]):8;
    omp_set_dynamic(0);
    vector<std::unique_ptr<Grid>> grids;
    if(channel){
        grids.emplace_back(new Grid(1,globe));
        grids.emplace_back(new Grid(1,eye,true));
    }else{
        grids.emplace_back(new Grid(0,sea));
        grids.emplace_back(new Grid(3,basalt));
        grids.emplace_back(new Grid(4,polar));
    }
    const bool layer=channel&&std::getenv("PERI_FILAMENT")&&std::atoi(std::getenv("PERI_FILAMENT"))==1;
    const bool lightning=layer&&std::getenv("PERI_LIGHTNING")&&std::atoi(std::getenv("PERI_LIGHTNING"))==1;
    const char* wind=std::getenv("PERI_GUSTS");
    const char* iceMode=std::getenv("PERI_CRYO");
    const char* swellMode=std::getenv("PERI_SURF");
    const char* magmaMode=std::getenv("PERI_MAGMA");
    const char* ovalMode=std::getenv("PERI_OVAL");
    const char* cloudMode=std::getenv("PERI_CLOUDS");
    const bool rainCycle=!channel&&cloudMode&&!std::strcmp(cloudMode,"1");
    const bool magnet=rainCycle||(!channel&&ovalMode&&!std::strcmp(ovalMode,"1"));
    const bool volcanism=magnet||(!channel&&magmaMode&&!std::strcmp(magmaMode,"1"));
    const bool swellSurface=volcanism||(!channel&&swellMode&&!std::strcmp(swellMode,"1"));
    const bool frozenSurface=swellSurface||(!channel&&iceMode&&!std::strcmp(iceMode,"1"));
    const bool gusts=frozenSurface||(!channel&&wind&&!std::strcmp(wind,"1"));
    const bool trajectories=layer&&std::getenv("PERI_PARCELS")&&std::atoi(std::getenv("PERI_PARCELS"))==1;
    if(trajectories&&!lightning&&!std::getenv("PERI_SPIN_TO"))return 11;
    const bool decks=trajectories&&std::getenv("PERI_DECKS")&&std::atoi(std::getenv("PERI_DECKS"))==1;
    if(decks)for(auto& g:grids)g->decks=std::make_unique<Grid::Decks>(g->s.size(),g->s.plane());
    const bool gyres=decks&&std::getenv("PERI_GYRES")&&!std::strcmp(std::getenv("PERI_GYRES"),"1");
    vector<uint32_t> payload(gyres?circulating:decks?precipitating:trajectories?transported:lightning?radiant:layer?extended:rainCycle?maritime:magnet?boreal:volcanism?molten:swellSurface?swells:frozenSurface?frozen:gusts?gusted:words(channel));
    using Clock=std::chrono::steady_clock;
    constexpr float dt=32;
    const char* path=std::getenv("PERI_CHECKPOINT");
    const char* spin=std::getenv("PERI_SPIN_TO");
    bool restored=false;
    std::shared_ptr<Jets> jets;
    std::shared_ptr<Filaments> plumes;
    if(channel&&!std::getenv("PERI_DISABLE_JETS")){
        jets=std::make_shared<Jets>();
        if(layer)grids.front()->plumes=plumes=std::make_shared<Filaments>(*jets);
        if(trajectories)grids.front()->stretch=std::make_shared<MaterialFlow>(*jets);
        for(auto& g:grids)g->connect(jets);
    }
    if(layer&&!jets)return 9;
    auto material=grids.front()->stretch;
    std::unique_ptr<Belts> belts,veil;
    if(jets){
        for(int j=0;j<168;++j){
            jets->advance(256);
            if(plumes){
                jets->invert();
                plumes->advance(*jets,256,j);
                if(material)material->advance(*plumes,256,j);
            }
        }
        belts=std::make_unique<Belts>(*jets);
        if(plumes)veil=std::make_unique<Belts>(*plumes);
    }
    if(path&&access(path,F_OK)==0){
        if(!recover(path,grids,channel)){
            std::fprintf(stderr,"Invalid restart for channel %d\n",channel);
            return 6;
        }
        restored=true;
    }
    if(jets){
        jets->invert();
        for(auto& g:grids)g->couple(!restored);
    }
    if(decks)for(auto& g:grids){
        g->feed(*plumes);
        if(!g->decks->initialized)g->changePhase(0.f);
    }
    std::unique_ptr<Cryosphere> sheet;
    if(frozenSurface){
        auto& polarGrid=*grids.back();
        sheet=std::make_unique<Cryosphere>(polarGrid);
        if(!restored||!sheet->recoverIce(path,polarGrid))sheet->equilibrate(polarGrid,dt);
    }
    std::unique_ptr<SurfaceWeather> waves;
    if(swellSurface){
        auto& oceanGrid=*grids.front();
        waves=std::make_unique<SurfaceWeather>(oceanGrid);
        if(!restored||!waves->recoverSurf(path,oceanGrid))waves->equilibrate(oceanGrid);
    }
    std::unique_ptr<Mantle> volcanic;
    if(volcanism){
        auto& surfaceGrid=*grids[1];
        volcanic=std::make_unique<Mantle>(surfaceGrid);
        if(!restored||!volcanic->recoverMagma(path,surfaceGrid))volcanic->equilibrate(surfaceGrid,dt);
    }
    std::unique_ptr<Electrojet> current;
    if(magnet){
        auto& polarGrid=*grids.back();
        current=std::make_unique<Electrojet>();
        if(!restored||!current->recoverOval(path,polarGrid))current->equilibrate(polarGrid,dt);
    }
    std::unique_ptr<RainCycle> drops;
    if(rainCycle){
        auto& oceanGrid=*grids.front();
        drops=std::make_unique<RainCycle>(oceanGrid);
        if(!restored||!drops->recoverClouds(path,oceanGrid))drops->equilibrate(oceanGrid,dt);
    }
    auto save=[&](){
        if(!checkpoint(path,grids,channel))return false;
        if(sheet&&!sheet->persist(path,*grids.back()))return false;
        if(waves&&!waves->persist(path,*grids.front()))return false;
        if(volcanic&&!volcanic->persist(path,*grids[1]))return false;
        if(current&&!current->persist(path,*grids.back()))return false;
        return !drops||drops->persist(path,*grids.front());
    };
    auto turn=[&](){
        if(jets&&grids.front()->steps%8==0){
            belts->hold(*jets,256);
            grids.front()->exchange();
            if(plumes){plumes->advance(*jets,256,168+grids.front()->steps/8);veil->hold(*plumes,256);}
            if(material)material->advance(*plumes,256,168+grids.front()->steps/8);
            for(auto& g:grids){g->couple(false);if(decks)g->feed(*plumes);}
        }
        for(auto& g:grids){
            g->evolve(dt);
            if(decks&&!(g->steps%2))g->changePhase(2*dt);
        }
        if(sheet)sheet->step(*grids.back(),dt);
        if(waves)waves->step(*grids.front(),dt);
        if(volcanic)volcanic->step(*grids[1],dt);
        if(current)current->step(*grids.back(),dt);
        if(drops)drops->step(*grids.front(),dt);
    };
    if(spin){
        uint32_t wanted=uint32_t(std::strtoul(spin,nullptr,10));
        if(!path||!wanted||wanted<grids.front()->steps)return 7;
        while(grids.front()->steps<wanted)turn();
        for(auto& g:grids)g->verify();
        if(!save())return 8;
        std::fprintf(stderr,"Prepared restart for channel %u at step %u\n",channel,wanted);
        return 0;
    }
    // Live, every volume has its moment: step 10+8k is due k intervals after WORLD_BEGAN (ms since 1970). So two machines that
    // start at any time show the same step at the same second, and one that fell behind works off two volumes at a time.
    // After more than ten minutes away it takes twenty: until it is on time nobody looks at it, unless it is the only one.
    const char* origin=std::getenv("WORLD_BEGAN");
    const int64_t began=origin?std::atoll(origin):0;
    if(!frames&&(!began||interval<=0))return 10;
    auto wall=[]{return int64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());};
    int64_t slot=-1;
    for(uint32_t frame=1;!frames||frame<=uint32_t(frames);frame++){
        auto start=Clock::now();
        int n=frame==1&&!restored?2:substeps;
        if(!frames){
            slot=max(slot+1,(max<int64_t>(0,wall()-began)+interval-1)/interval);
            const int64_t wanted=10+8*slot-int64_t(grids.front()->steps);
            n=wanted<=0?0:int(min<int64_t>(wanted,frame==1&&!restored?10:wanted>800?160:16));
        }
        for(int i=0;i<n;i++)turn();
        const bool shadows=decks&&std::getenv("PERI_CAST")&&std::atoi(std::getenv("PERI_CAST"))==1;
        Vec star=sun;
        if(shadows){
            if(ephemeris::enabled()){
                const insolation::Drive lamp(1,double(grids.front()->steps));
                star={lamp.main.x,lamp.main.y,lamp.main.z};
            }
            // Both volumes have to be ready before tracing the first ray.
            for(auto& g:grids)g->prepareDensity();
        }
        Grid::Direct direct{*grids.front(),*grids.back(),star};
        for(auto& g:grids){
            g->verify();
            g->pack(payload,shadows?&direct:nullptr);
            if(gusts)g->winds(payload);
        }
        if(sheet)sheet->pack(payload);
        if(waves)waves->pack(payload);
        if(volcanic)volcanic->pack(payload);
        if(current)current->pack(payload);
        if(drops)drops->pack(payload);
        if(plumes)plumes->pack(payload);
        if(lightning)discharge(grids,payload);
        if(material)material->pack(payload);
        if(decks)grids.back()->section(payload);
        if(gyres)Gyres{*grids.front(),*grids.back(),*material}.pack(payload);
        double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        if(!frames){
            const int64_t early=began+slot*interval-wall();
            if(early>0)std::this_thread::sleep_for(std::chrono::milliseconds(early));
        }
        uint32_t header[]={magic,uint32_t(channel),frame,uint32_t(payload.size()*4),
            uint32_t(grids.front()->steps),uint32_t(ms*1000),uint32_t(dt),uint32_t(interval)};
        if(std::fwrite(header,sizeof(header),1,stdout)!=1||
           std::fwrite(payload.data(),4,payload.size(),stdout)!=payload.size()||
           std::fflush(stdout)!=0)return 1;
        if(frames)std::fprintf(stderr,"channel %u frame %u step %u cells %zu %.2f ms\n",channel,frame,header[4],payload.size(),ms);
        if(path&&(!interval||frame%4==1||frame==uint32_t(frames))&&!save())
            std::fprintf(stderr,"Could not persist channel %d\n",channel);
    }
    return 0;
}
