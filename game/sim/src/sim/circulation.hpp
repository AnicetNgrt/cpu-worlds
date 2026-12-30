#pragma once
#include "sphere-grid.hpp"
#include "../render/solar-drive.hpp"
#include "../render/fields.hpp"
#include "../render/rainfall.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>
// Two rotating, stratified, moist layers. The prognostic variables of each
// column are normalized thickness, horizontal momentum, thermal anomaly,
// vapour, condensed tracer and vertical velocity. Edges transport layer
// mass first, then its cargo. Source terms exchange moisture, latent heat
// and momentum between the layers and the surface. The same Pelagos
// integration runs upstream of the precipitation solver.
namespace storm {
struct Layer { P wind; float m,t,q,c,w; };
struct alignas(64) Column {Layer low,high;};
static_assert(sizeof(Column)==64);
struct Site {
    float bed,sea,sun,coriolis;
    float temperature,humidity,plume,reservoir;
    P inflow[2],slope;
    float relief,normal,front;
};
struct Seed { P center; float size,anomaly,depth; };
struct Diagnosis {
    P wind;
    float pressure,temp,humidity,vertical,stratus,anvil;
    Diagnosis operator+(Diagnosis b)const{
        return {wind+b.wind,pressure+b.pressure,temp+b.temp,humidity+b.humidity,
                vertical+b.vertical,stratus+b.stratus,anvil+b.anvil};
    }
    Diagnosis operator-(Diagnosis b)const{
        return {wind-b.wind,pressure-b.pressure,temp-b.temp,humidity-b.humidity,
                vertical-b.vertical,stratus-b.stratus,anvil-b.anvil};
    }
    Diagnosis operator*(float f)const{
        return {wind*f,pressure*f,temp*f,humidity*f,vertical*f,stratus*f,anvil*f};
    }
};
class Air {
    static constexpr float coupling=.24f;
    static constexpr int spin=8;
    static constexpr float dt=float(synoptic::step)/spin;
    const Mesh& mesh;
    const int planet;
    const uint32_t seed;
    const float radius,twiceOmega,c2;
    const bool coupled;
    const P pole,xAxis,zAxis;
    static P axis(int planet){
        return planet==0&&ephemeris::enabled()?P{float(ephemeris::polar.x),float(ephemeris::polar.y),float(ephemeris::polar.z)}.unit():P{0,1,0};
    }
    vector<Column> cells,work;
    vector<Diagnosis> summary;
    vector<Site> ground;
    static inline float expNear(float x){
        float a=1.f+bound(x,-5.7f,3.8f)*(.015625f);
        a=sq(a);a=sq(a);a=sq(a);a=sq(a);a=sq(a);return sq(a);
    }
    float capacity(float t,int k)const{
        // Vapour reference mixing ratio in g/kg. The temperature
        // variable is a reduced vapour-equivalent degree Celsius.
        return (k?6.61f:3.88f)*expNear(t*(.071f-.000248f*t));
    }
    inline float jet(float phi,int k)const{
        float a=std::abs(phi),speed;
        if(planet==3){
            speed=(8.5f+20.1f*k)*(1.26f*bell((a-.337f)*9.11f)-.86f*bell(a*7.1f)
                   -1.11f*bell((a-.703f)*8.71f)+.737f*bell((a-1.071f)*8.96f));
        }else if(planet==4){
            speed=(11.27f+24.5f*k)*(1.01f*bell((a-1.05f)*5.97f)-.75f*bell((a-.499f)*5.3f)
                   +.37f*bell(a*5.22f));
        }else{
            speed=(7.85f+18.34f*k)*(1.5f*bell((a-.728f)*5.03f)-.721f*bell((a-.214f)*4.12f)
                   -.52f*bell((a-1.24f)*6.37f));
        }
        return speed*(coupled?1.332f:2.19f)*bound((1.57f-a)*4.f);
    }
    static constexpr int levels=1024;
    std::array<float,levels+1> mass[2];
    void hydrostatic(){
        // Integrate the latitude-dependent, coupled gradient-wind
        // balance for the initial zonal flow in both decks.
        double area=0,sum[2]={},p[2]={};
        for(int i=0;i<=levels;i++){
            double phi=(.5*pi*i)/levels;
            if(i){
                double a=(.5*pi*(i-.5))/levels;
                for(int l=0;l<2;l++){
                    double speed=jet(float(a),l);
                    p[l]-=speed*(twiceOmega*radius*std::sin(a)+speed*std::tan(a))*(.5*pi/levels)/c2;
                }
            }
            for(int l=0;l<2;l++){
                double q=(p[l]-coupling*p[1-l])/(1.-sq(coupling));
                mass[l][i]=float(q);sum[l]+=q*std::cos(phi);
            }
            area+=std::cos(phi);
        }
        for(int l=0;l<2;l++)for(auto& x:mass[l])x+=float(1.-sum[l]/area);
    }
    vector<Seed> vortices()const{
        vector<Seed> list;
        auto pair=[&](P v,float size,float anomaly,float width,bool secondary){
            P n=v.unit(),east=pole.cross(n).unit(),north=n.cross(east);
            list.push_back({n,size,anomaly,width});
            if(secondary){
                float a=size/radius;
                list.push_back({(n+east*(a*2.71f)+north*(a*.58f)).unit(),
                                size*.71f,anomaly*.69f,width*.842f});
            }
        };
        if(planet==0){
            pair({-.83902f,-.178f,-.51415f},468000,.157f,.934f,true);
            pair({-.21f,.377f,.87f},610000,.112f,.851f,true);
            pair({-.734f,.574f,-.327f},950000,.076f,.592f,false);
            pair({-.864f,.293f,.129f},391000,.075f,.846f,false);
        }else if(planet==3){
            pair({-.568f,.336f,-.771f},883000,.117f,.967f,true);
            pair({-.781f,-.12f,.539f},528000,.129f,.804f,true);
        }else{
            pair({-.458f,.856f,.13f},1367000,.149f,.934f,true);
            pair({-.225f,-.916f,.182f},975000,.139f,.815f,false);
            pair({-.748f,-.387f,-.495f},596000,.093f,.627f,true);
        }
        // Seed extratropical perturbations. After initialization there
        // are no prescribed vortex tracks or rotating texture layers.
        for(int j=0;j<(planet==3?35:23);j++){
            uint32_t k=seed+j*0x4568fb31u;
            float lat=(.25f+.68f*random(k))*((j&1)?1:-1);
            float a=float(2*pi)*random(k+1);
            float l=std::sqrt(1.f-lat*lat);
            P n={l*std::sin(a),lat,l*std::cos(a)};
            if(coupled)n=xAxis*n.x+pole*n.y+zAxis*n.z;
            float r=(.034f+.046f*random(k+2))*radius;
            bool free=true;
            for(auto& q:list)if((n-q.center).length()*radius<(r+q.size)*1.69f)free=false;
            if(free)list.push_back({n,r,.036f+.058f*random(k+3),.441f+.451f*random(k+4)});
        }
        return list;
    }
    void initialize(int i,const vector<Seed>& seeds){
        P n=mesh.cell[i].n;
        P east=pole.cross(n).unit(),north=n.cross(east);
        const float identity=bound(pole.dot(n),-1.f,1.f);
        float latitude=std::asin(identity),longitude=std::atan2(n.x,n.z);
        const float track=coupled?std::atan2(xAxis.dot(n),zAxis.dot(n)):longitude;
        Site& g=ground[i];auto& self=cells[i];
        g.coriolis=twiceOmega*identity;
        g.sun=ephemeris::enabled()?0.f:n.dot(P{-.82f,.34f,-.085f}.unit());
        // A 70-110 km control volume uses bed and basin relief. Metre
        // river banks and individual outcrops are subgrid at this level.
        peri::geo::Frame frame;
        double r=double(radius)*1.e-6+.04;
        frame.init(planet,r*n.x,r*n.y,r*n.z);
        g.bed=frame.level;
        g.sea=planet==0&&frame.raw<0?1.f:0.f;
        float bed=(frame.level-7790.f)*.001f;
        g.relief=bound(bed,-4.5f,6.f);
        float a=wake(n,3.478f,seed),b=wake(n,10.277f,seed+1);
        float c=wake(n+P{b,-a,a}*.0137f,27.56f,seed+2);
        float moisture=.549f+.197f*a+.171f*b+.119f*c;
        float heat=19.45f-35.84f*sq(identity)+5.42f*g.sun+2.49f*a;
        g.plume=0;
        if(planet==0){
            using peri::geo::climate::Planet;
            auto clim=peri::geo::climate::annual().at(
                bound(.5f+float(.5/pi)*longitude)*Planet::width,
                bound(.5f+float(1./pi)*(coupled?std::asin(n.y):latitude))*(Planet::height-1));
            float record=.384f*moisture+.29f*clim.rain+.322f*clim.convergence+.141f*g.sea+.114f;
            if(coupled){
                // Use the climatological soil only on land. The water body
                // supplies its own moisture. The wet belt in the annual
                // climatology cannot stand for a persistent pressure front.
                float land=.433f+.279f*clim.rain+.109f*clim.convergence+.113f*a;
                float water=.805f+.064f*a+.008f*c;
                moisture=blend(blend(land,water,g.sea),record,.089f);
            }else moisture=record;
            heat+=2.27f*clim.temperature-.89f-3.46f*max(0.f,bed);
        }else if(planet==3){
            g.plume=ramp(.417f-.61f*bed+.52f*max(0.f,b));
            heat+=3.81f+7.61f*g.plume;moisture+=.28f*g.plume-.115f;
        }else{
            heat-=12.f+4.41f*max(0.f,bed);moisture+=.111f;
        }
        g.temperature=bound(heat,-39.f,37.f);
        g.humidity=bound(moisture,.238f,.966f);
        g.reservoir=(planet==0?.48f+.43f*g.sea:planet==3?.37f+.73f*g.plume:.731f);
        float y=float(levels*2./pi)*std::abs(latitude);
        int k=min(levels-1,int(y));
        for(int l=0;l<2;l++){
            Layer& p=l?self.high:self.low;
            p.m=blend(mass[l][k],mass[l][k+1],y-k);
            g.inflow[l]=east*jet(latitude,l);
            p.wind=g.inflow[l]+east*((4.67f+3.f*l)*a+4.12f*b)+north*(4.41f*b+3.46f*c);
        }
        g.normal=self.low.m-self.high.m;
        // Analytic gradient-wind initial condition. Follow moisture
        // backward in the differential velocity field before publishing
        // the first frame so even the first storm has wrapped fronts.
        P parcel=n;
        float pressure=0,ring=0,eye=0;
        for(auto& s:seeds){
            P offset=n-s.center;
            float square=offset.dot(offset)*sq(radius/s.size);
            if(square>25.f)continue;
            float d=std::sqrt(square),k=std::exp(-.5f*square),m=s.anomaly*k;
            const float lat=pole.dot(s.center);
            float handed=lat<0?-1.f:1.f;
            float g0=twiceOmega*std::abs(lat)*s.size;
            float speed=.5f*(std::sqrt(g0*g0+4.f*(1.f+coupling*.47f)*c2*m)-g0);
            P tangent=s.center.cross(n)*(handed*speed*(radius/s.size));
            self.low.wind=self.low.wind+tangent;
            self.high.wind=self.high.wind+tangent*(.28f+.47f*s.depth);
            self.low.m-=m;self.high.m-=m*.43f;
            float t=-handed*86000.f*speed/s.size*(coupled?.79f:1.f);
            float ax=s.center.dot(parcel);
            P perp=parcel-s.center*ax;
            parcel=s.center*ax+perp*std::cos(t)+s.center.cross(perp)*std::sin(t);
            pressure+=m;
            ring+=s.depth*(bell((d-.77f)*2.71f)+.34f*bell((d-1.68f)*2.38f));
            eye+=bell(d*3.93f)*s.depth;
        }
        if(coupled){
            // The initially balanced pressure anomaly wraps a horizontal
            // entropy gradient. There is no prescribed circular cloud track.
            float stripe=wake(parcel,12.7f,seed+65u);
            ring=ring*.582f*(.93f+.91f*stripe);
            eye*=.69f;
        }
        float front=0;
        float beltY=pole.dot(parcel);
        for(int band=-1;band<=1;band+=2){
            float phi=sinf((planet==3?.561f:planet==4?.814f:.684f)+.127f*std::sin(3*track+.74f*band)
                           +.067f*std::sin(7*track-1.14f*band)+.047f*a);
            front+=bell((beltY-band*phi)*(planet==4?15.7f:21.9f));
        }
        if(planet==0)front+=.546f*bell((beltY-.076f*std::cos(track)-.096f*a)*17.72f);
        g.front=front+(.12f*c);
        float belt=planet==3?.31f*std::cos(beltY*22.f+2.07f*b):0.f;
        float head=wake(parcel,17.1f,seed+3),detail=wake(parcel,47.41f,seed+4);
        float moist=g.humidity+.361f*front+.531f*ring+.197f*head+.104f*detail+belt-.631f*eye;
        if(coupled)moist=.89f*g.humidity+.228f*front+.429f*ring+.178f*head+.051f*detail-.511f*eye;
        float temp=g.temperature+1.54f*head+1.17f*b+15.3f*pressure;
        if(coupled)temp+=4.71f*wake(parcel,5.2f,seed+453)+1.85f*head;
        self.low.t=temp;self.high.t=temp-27.8f-2.f*front-3.26f*c;
        self.low.q=bound(moist,.14f,1.08f)*capacity(self.low.t,0);
        self.high.q=bound(moist*.89f+.13f*ring,.094f,1.043f)*capacity(self.high.t,1);
        self.low.c=max(0.f,moist-.679f)*1.58f;self.high.c=max(0.f,moist-.743f)*1.72f;
        if(coupled){
            self.low.c=max(0.f,moist-.618f)*.727f;
            self.high.c=max(0.f,moist-.792f)*.967f;
        }
        self.low.w=.71f*ring+.231f*front+.314f*c-.413f*eye;
        self.high.w=.47f*self.low.w-.076f*head;
    }
#include "column-flux.hpp"
};
} // namespace storm
