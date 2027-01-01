// A world step on a background CPU. The output is the weather map used by
// the volume tracer, rain and shadow rays. No camera, lens or pixel enters
// the calculation. One column per cell of the cubed sphere, two wind levels.
#include "cloud_ground.hpp"
#include "cloud_analysis.hpp"
#include "../simulate/near_sky.hpp"
#include "../state/sphere.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <string_view>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {
using namespace cw;
using live::Surface;
enum {Trade, Fair, Streets, Towers, Storm, Closed, Open, Layer, Ice, None=15};
constexpr double radius=10007790.;
constexpr float dt=60.f;
float cap(float v){return std::clamp(v,0.f,1.f);}
float ramp(float v){float a=cap(v);return a*a*(3.f-2.f*a);}
float blend(float a,float b,float w){return a+(b-a)*w;}
float norm(float x,float y){return std::sqrt(x*x+y*y);}
uint8_t byte(float x){return uint8_t(std::clamp(x+.5f,0.f,255.f));}
// kg water per m² of a 1000 kg/m² air column. Include the pressure
// correction for a parcel that has risen from sea level.
float saturation(float t,float z){
    float es=6.112f*std::exp(17.67f*t/(243.5f+t));
    return 622.f*es/(1013.25f*std::exp(-z/8180.f)-es);
}
struct Location {
    V3 p,low,high;
    float base,heat,wet,land;
};
struct Edge {
    int cell;
    float wind,jet; // signed area crossing the edge per step, in km²
};
struct CellData {
    Edge e[4];
    float invArea,source,forcing,lift,sat,temp,water,upper,instability,vent;
};
struct Parcel {
    float vapour,cloud,rain,ice,heat,lift;
    float total()const{return vapour+cloud+rain+ice;}
};
struct Mesoscale {
    const int n,count;
    const live::Analysis& analysis;
    const std::vector<NearPlace>& surfaceAir;
    const std::vector<Surface>& surface;
    std::vector<Location> geo;
    std::vector<CellData> mesh;
    std::vector<Parcel> air,next;
    std::vector<float> fall;
    // Cover is the fractional area of cloudy columns in an air mass.
    // Condensation is nonlinear, so convert first, then average the area.
    struct Scene {float low,upper,plume,base,rain,instability,ice;};
    std::vector<Scene> scene;
    double initial=0,source=0,precip=0;
    Mesoscale(const NearHead& header,const live::Analysis& a,const std::vector<Surface>& s,const std::vector<NearPlace>& boundary):
        n(header.weather),count(n*n*6),analysis(a),surfaceAir(boundary),surface(s),
        geo(count),mesh(count),air(count),next(count),fall(count),scene(count){}
    static Cell neighbor(Cell c,int d,int n){
        if(d<2)c.x+=d?1:-1;else c.y+=d==3?1:-1;
        return wrap(n,c);
    }
    int index(Cell c)const{return int((c.face*n+c.y)*n+c.x);}
    Cell address(int i)const{return {i/n/n,i%n,i/n%n};}

    void meshAndWind(){
        // All vectors live in the same rotating frame, including at a cube seam.
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const auto& g=surface[i];
            const V3 p=cell_direction(n,address(i));
            const auto syn=analysis.at(p);
            float wet=cap(g.rain/std::max(100.f,g.evaporation));
            float land=ramp((g.height+30.f)/60.f);
            float z=std::max(g.height,0.f);
            float t=std::clamp(g.temperature-.0061f*z,-56.f,37.f);
            // The broad flow also carries the boundary layer eddies of the
            // finer weather grid. Use the analysed wind aloft to shear them.
            const auto& d=surfaceAir[i];
            const V3 east=unit(cross(V3{0,0,1},p)),north=cross(p,east);
            V3 lower=(east*d.wind[0]+north*d.wind[1])*.5;
            V3 upper=(east*d.wind[2]+north*d.wind[3])*.5;
            geo[i]={p,lower*1.03+(syn.low-p*dot(p,syn.low))*.57,upper*.9+
                    (syn.jet-p*dot(p,syn.jet))*.5,z,t,blend(1.f,wet,land),land};
        }
        // The large-scale pressure gradient follows the air column, not
        // every individual summit. Smooth transport winds and column
        // height on the sphere before differentiating them. The real
        // surface still sets the minimum lifting condensation level.
        {
            std::vector<Location> scratch(count);
            for(int step=0;step<9;step++){
                #pragma omp parallel for schedule(static)
                for(int i=0;i<count;i++){
                    const Location& a=geo[i];
                    Location b=a;
                    const Cell c=address(i);
                    for(int k=0;k<4;k++){
                        const auto& t=geo[index(neighbor(c,k,n))];
                        b.low=b.low+(t.low-a.low)*.17;
                        b.high=b.high+(t.high-a.high)*.17;
                        b.base+=.16f*(t.base-a.base);
                        b.heat+=.16f*(t.heat-a.heat);
                        b.wet+=.12f*(t.wet-a.wet);
                    }
                    b.low=b.low-a.p*dot(b.low,a.p);
                    b.high=b.high-a.p*dot(b.high,a.p);
                    scratch[i]=b;
                }
                scratch.swap(geo);
            }
        }
        // Face areas use the metric of the equiangular cubed sphere.
        // Project each vector onto the normal to the *shared edge*, not
        // one of the two skewed coordinate directions at its midpoint.
        double area=0;float cfl=0;
        #pragma omp parallel for schedule(static) reduction(+:area) reduction(max:cfl)
        for(int i=0;i<count;i++){
            auto& m=mesh[i];auto c=address(i);
            const auto& a=geo[i];const auto& g=surface[i];
            const auto syn=analysis.at(a.p);
            const NearPlace& d=surfaceAir[i];
            V3 corner[4];
            for(int j=0;j<4;j++)corner[j]=direction(c.face,2.*(c.x+(j&1))/n-1.,2.*(c.y+(j>>1))/n-1.);
            const double size=.5*length(cross(corner[3]-corner[0],corner[2]-corner[1]))*radius*radius;
            m.invArea=float(1.e6/size);area+=size;
            float outgoing=0,highOut=0,div=0,divHigh=0,slope=0,thermal=0;
            for(int k=0;k<4;k++){
                const int j=index(neighbor(c,k,n));
                const auto& b=geo[j];
                const int first=k<2?k:2*(k-2),last=first+(k<2?2:1);
                V3 side=corner[last]-corner[first];
                const double width=length(side)*radius;
                V3 normal=unit(cross(corner[first],corner[last]));
                if(dot(normal,b.p-a.p)<0)normal=normal*(-1.);
                const double scale=.5*width*dt*1.e-6;
                const float f=float(dot(a.low+b.low,normal)*scale);
                const float u=float(dot(a.high+b.high,normal)*scale);
                m.e[k]={j,f,u};
                outgoing+=std::max(0.f,f);highOut+=std::max(0.f,u);
                div+=f;divHigh+=u;
                slope+=f*(b.base-a.base)*.5f;
                thermal+=f*((b.heat+.0061f*b.base)-(a.heat+.0061f*a.base))*.5f;
            }
            cfl=std::max(cfl,m.invArea*std::max(outgoing,highOut));
            // Upslope flow and convergence supply lift. Flow over a lee
            // slope warms and dries. Upper divergence exhausts a rising column.
            float rise=std::clamp(slope*m.invArea/dt,-2.f,2.f);
            float front=std::clamp(-thermal*m.invArea*3600.f/dt,-2.f,2.f);
            float convergence=std::clamp((divHigh*.24f-div)*m.invArea*1250.f/dt,-.45f,.45f);
            m.lift=std::clamp(.48f*rise+1.32f*convergence+.064f*front+
                         .32f*syn.w+.034f*syn.divergence+.24f*syn.push,-.7f,.7f);
            // Keep the dry mass of the mixed layer fixed. A converging
            // column vents air upward, a divergent one draws drier air
            // from above. This prevents a false pressure jump over a ridge.
            m.vent=div*m.invArea;
            float low=.64f*(d.cover/255.f)+.36f*(1.f-std::exp(-4.3f*syn.cloud));
            m.instability=cap((a.heat+2.f)*.014f+.24f*a.wet+.063f*syn.thermal+.21f*syn.aloft-.055f*syn.cold);
            const float lcl=std::clamp(115.f+2410.f*(1.f-syn.rh),150.f,3200.f);
            float mixing=blend(830.f,1610.f,m.instability)+270.f*a.land;
            float slab=a.base+mixing;
            m.temp=std::max(-64.f,a.heat-.0095f*mixing);
            m.sat=saturation(m.temp,slab);
            // Moisture imported through the free troposphere belongs to
            // the *same* air mass as the winds, upper anvil and cold pool.
            float moist=std::min(saturation(std::max(-65.f,a.heat-.008f*lcl),a.base),m.sat*1.03f);
            float rh=std::clamp(.50f+.27f*syn.rh+.355f*low+.084f*(g.cover-.4f)+.04f*(a.wet-.5f),.27f,1.042f);
            m.water=blend(moist,m.sat*rh,.87f);
            // Evaporation in kg/m² over this step. Lower saturation deficit
            // suppresses the supply. Over dry land it is water limited.
            m.source=std::clamp(g.evaporation/31557600.f,0.f,.00018f)*dt*a.wet;
            m.forcing=std::clamp((1.f-low*.75f)*(.18f+.6f*a.land)*(1.f-a.wet*.67f),0.f,.85f);
            m.upper=.055f*(1.f-std::exp(-1.14f*syn.ice))+
                   .105f*(d.high_cover/255.f)*std::exp2((float(d.high_thick)-170.f)/86.f);
            air[i]={m.water,std::min(syn.cloud,.23f)*.61f+.17f*low*low,std::min(.16f,syn.rain),m.upper,
                     -.26f*syn.cold,265.f*syn.w};
        }
        std::printf("cells %d, sphere %.9f, peak outgoing %.5f\n",count,area/(4*M_PI*radius*radius),cfl);
        if(cfl>.9f||std::abs(area/(4*M_PI*radius*radius)-1.)>.0001)throw std::runtime_error("invalid transport grid");
        initial=mass();
    }
    double mass()const{
        double total=0;
        #pragma omp parallel for reduction(+:total)
        for(int i=0;i<count;i++)total+=double(air[i].total())/mesh[i].invArea;
        return total;
    }
    // The same face flux leaves one column and enters its neighbour.
    // Rain follows the low wind. Detrained ice follows the upper wind.
    // The rain-cooled outflow carries water outward along temperature
    // gradients, giving ascent at the moving edges of the cold pool.
    void advance(){
        double add=0,lost=0;
        #pragma omp parallel for schedule(static) reduction(+:add,lost)
        for(int i=0;i<count;i++){
            const auto& m=mesh[i];
            const Parcel centre=air[i];
            Parcel a=centre;
            float cooling=0,thermal=0;
            for(const auto& e:m.e){
                const auto& up=air[e.cell];
                float pool=std::clamp((up.heat-centre.heat)*.00133f,-.009f,.009f);
                float low=(e.wind+200.f*pool)*m.invArea,high=e.jet*m.invArea;
                // The temperature and vertical displacement are intensive.
                // Liquid, vapour, rain and ice are carried as column masses.
                const auto& from=low>0?centre:up;
                a.vapour-=low*from.vapour;
                a.cloud-=low*from.cloud;
                a.rain-=low*from.rain;
                a.ice-=high*(high>0?centre.ice:up.ice);
                float exchange=std::max(0.f,-low)+.008f;
                a.heat+=exchange*(up.heat-centre.heat);
                a.lift+=exchange*(up.lift-centre.lift);
                cooling-=pool*200.f*m.invArea;
                thermal+=.25f*(centre.heat-up.heat);
            }
            // Surface and free-troposphere exchange. Moisture crossing these
            // boundaries and rain leaving the column enter the budget below.
            float boundary=m.source*cap(3.f*(1-a.vapour/m.sat));
            float mixing=(m.water-a.vapour)*(dt/6750.f)+m.vent*(m.vent<0?centre.vapour:m.water*.87f);
            float cirrus=(m.upper-a.ice)*(dt/16500.f);
            a.vapour+=boundary+mixing;
            a.ice+=cirrus;
            add+=double(boundary+mixing+cirrus)/m.invArea;

            float w=m.lift+std::clamp(cooling*(900.f/dt),-.27f,.45f)+
                    m.instability*std::clamp(.12f*thermal+.09f*a.heat,-.35f,.48f);
            a.lift=std::clamp(a.lift+dt*(w-a.lift/1800.f),-750.f,1300.f);
            a.heat+=(m.forcing-.4f*a.cloud-a.heat)*(dt/2400.f);
            // A displaced parcel cools by expansion. The linearised saturation
            // adjustment includes the temperature change from latent heat.
            float gain=std::clamp(.061f-.00051f*m.temp,.052f,.103f);
            float exponent=gain*(a.heat-.0071f*a.lift);
            float sat=m.sat*std::exp(std::clamp(exponent,-1.7f,1.4f));
            float excess=(a.vapour-sat)/(1.f+2.45f*gain*sat);
            float cond=std::clamp(excess*.48f,-a.cloud,a.vapour);
            a.vapour-=cond;a.cloud+=cond;a.heat+=2.45f*cond;
            // Detrain a share of the condensate into a faster anvil.
            float convect=cap((a.lift-155.f)/575.f)*m.instability;
            float freeze=cap(.5f-m.temp/24.f);
            float ice=a.cloud*(.043f*convect+.012f*freeze);
            a.ice+=ice;a.cloud-=ice;
            float shed=a.ice*(.006f+.012f*cap(a.ice));
            a.ice-=shed;
            float drops=std::max(0.f,a.cloud-.085f)*(.049f+.18f*cap(a.rain));
            a.cloud-=drops;a.rain+=drops+shed;
            float evap=std::min(a.rain*.31f,std::max(0.f,sat-a.vapour)*.084f);
            a.rain-=evap;a.vapour+=evap;a.heat-=2.45f*evap;
            float rain=a.rain*.19f;
            a.rain-=rain;fall[i]+=rain;
            lost+=double(rain)/m.invArea;
            next[i]=a;
        }
        source+=add;precip+=lost;air.swap(next);
    }
    void verify()const{
        double error=mass()-initial-source+precip;
        std::printf("mass initial %.9g supply %.9g rain %.9g relative error %.9g\n",initial,source,precip,error/initial);
        if(!std::isfinite(error)||std::abs(error)>initial*1.e-5)throw std::runtime_error("unbalanced moisture transport");
        for(const auto& a:air)
            if(!(a.cloud>=0&&a.vapour>=0&&a.ice>=0&&a.rain>=0&&std::isfinite(a.total()+a.heat+a.lift)))
                throw std::runtime_error("negative or nonfinite column");
    }

    void cover(){
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const auto& a=air[i];const auto& g=geo[i];const auto& m=mesh[i];
            const float relative=cap(a.vapour/m.sat);
            const float plume=cap((a.lift+65.f)/745.f)*m.instability;
            // Partial columns at the edge of saturation are represented by
            // a subcolumn spread driven by vertical motion and ventilation.
            const float width=.11f+.074f*m.instability+.024f*cap(m.lift*3.f);
            const float mist=ramp((relative-1.f+width)/width)*(.45f+.16f*m.instability);
            const float path=1.f-std::exp(-13.4f*a.cloud);
            const float upper=1.f-std::exp(-4.55f*a.ice);
            const float rain=cap(.74f*ramp(a.rain/.11f)+.26f*ramp(fall[i]/1.8f));
            const float low=cap(path+.18f*rain+mist*(1.f-path));
            const float base=g.base+std::max(335.f,530.f+(1.f-relative)*3880.f-.35f*a.lift);
            scene[i]={low,upper,plume,base,rain,m.instability,a.ice};
        }
        // Take fractional cloud cover over a neighbourhood of the size of
        // the updraft. Use the same metric and neighbours as the transport.
        std::vector<Scene> scratch(count);
        for(int step=0;step<4;step++){
            #pragma omp parallel for schedule(static)
            for(int i=0;i<count;i++){
                const auto& m=mesh[i]; const auto& a=scene[i];
                Scene b=a;
                for(auto& e:m.e){
                    const Scene& t=scene[e.cell];
                    const float w=.15f*std::min(1.f,m.invArea/mesh[e.cell].invArea);
                    b.low+=w*(t.low-a.low);b.upper+=w*(t.upper-a.upper);
                    b.plume+=w*(t.plume-a.plume);b.base+=w*(t.base-a.base);
                    b.rain+=w*(t.rain-a.rain);b.instability+=w*(t.instability-a.instability);
                    b.ice+=w*(t.ice-a.ice);
                }
                scratch[i]=b;
            }
            scratch.swap(scene);
        }
    }
    // A marine inversion is thin. Estimate the vertical excursion of the
    // lifting condensation level along the low wind over one mixing time.
    // Use the finite-volume fluxes, including across cube edges. Flow
    // along a ridge is different from flow over it, and two slopes of a
    // ridge can cancel their mean rise without cancelling the turbulence.
    float baseOf(int i)const{
        return std::min(9900.f,std::max(surface[i].height+240.f,scene[i].base));
    }
    float excursion(int i,float base)const{
        const auto& cell=mesh[i];
        float flux=0,variance=0;
        for(const auto& edge:cell.e){
            const float weight=std::abs(edge.wind);
            const float dz=baseOf(edge.cell)-base;
            flux+=weight;variance+=weight*dz*dz;
        }
        // Each face carries both its upstream and downstream measure.
        const float fraction=cap(.5f*flux*cell.invArea*(1800.f/dt));
        return fraction*std::sqrt(variance/std::max(flux,1.e-6f));
    }
    NearPlace project(int i)const{
        NearPlace p{};
        const auto& a=air[i];const auto& g=geo[i];const auto& m=mesh[i];
        const Scene& sky=scene[i];
        float low=sky.low,upper=sky.upper,convective=sky.plume;
        const V3 east=unit(cross(V3{0,0,1},g.p)),north=cross(g.p,east);
        float u=float(dot(g.low,east)),v=float(dot(g.low,north));
        float du=float(dot(g.high,east))-u,dv=float(dot(g.high,north))-v;
        auto code=[](float v){return int8_t(std::clamp(std::lround(2.f*v),-127l,127l));};
        p.wind[0]=code(u);p.wind[1]=code(v);p.wind[2]=code(u+du);p.wind[3]=code(v+dv);
        float shear=norm(du,dv),wind=norm(u,v);
        const float base=baseOf(i);
        // Longitudinal rolls require vertical shear in a shallow mixed
        // layer. Cold, stable marine air makes a sheet. A precipitating
        // and decoupled layer opens cells. Stronger plumes become towers.
        int k=None;
        if(low>.013f){
            if(convective>.44f&&sky.rain>.5f&&upper>.51f)k=Storm;
            else if(convective>.31f||(low>.52f&&sky.instability>.72f&&sky.rain>.51f))k=Towers;
            else if(low>.54f)k=(sky.instability>.45f&&sky.rain>.125f)?Open:Closed;
            else if(wind>6.f&&shear>4.5f&&sky.instability>.32f&&sky.instability<.66f&&
                    std::fabs(u*dv-v*du)<wind*shear*.55f)k=Streets;
            else if(low>.295f)k=sky.instability>.55f?Open:Closed;
            else k=base-g.base>870.f?Fair:Trade;
        }
        // When the excursion exceeds two local deck depths, use the
        // sheared mid-level cloud calculation. Keep the forecast's cover,
        // wind, base and time. The template supplies the vertical structure.
        float depth=std::clamp(.8f+.33f*m.instability+.55f*convective+.00046f*a.lift,.55f,1.6f);
        if(k==Closed&&g.land>.5f){
            const float displaced=excursion(i,base);
            if(displaced>400.f*depth){
                k=Layer;
                depth=std::clamp((200.f*depth+.5f*displaced)/600.f,.65f,1.6f);
            }
        }
        int j=upper>.02f?Ice:None;
        auto heading=[](float e,float n){return int(std::lround(std::atan2(n,e)*8/M_PI))&15;};
        int angle=(k==Streets||k==Layer)?heading(u,v):heading(du,dv);
        p.kind=uint8_t(k|j<<4);
        p.turn=uint8_t(angle|(heading(u+du,v+dv)<<4));
        p.cover=k==None?0:byte(255.f*low);p.high_cover=j==None?0:byte(255.f*upper);
        p.base=byte(base/40.f);
        p.high_base=byte(std::clamp(7450.f+52.f*g.heat+1250.f*convective-a.lift,5700.f,12500.f)/80.f);
        p.high_thick=byte(std::clamp(134.f+32.f*std::log2(std::max(.25f,19.f*sky.ice)),64.f,244.f));
        p.stretch=byte(64.f*depth);
        return p;
    }
};
}

int main(int argc,char** argv){
    if(argc!=6)return std::fprintf(stderr,"mesoscale input.near surface.bin storm.bin steps output.near\n"),2;
    std::ifstream in(argv[1],std::ios::binary),terrain(argv[2],std::ios::binary);
    NearHead head;
    if(!in.read(reinterpret_cast<char*>(&head),sizeof(head))||std::memcmp(head.magic,"CWNEAR05",8)||
       head.weather!=1024||head.kinds!=9||head.map<=int64_t(sizeof(head))||head.map>(1LL<<30)||
       head.bytes!=head.map+int64_t(sizeof(NearPlace))*6*head.weather*head.weather)
        throw std::runtime_error("invalid reference sky");
    std::vector<char> guard(head.map);
    std::vector<NearPlace> deck(6*head.weather*head.weather),out(deck.size());
    std::vector<Surface> ground(deck.size());
    in.seekg(0);
    if(!in.read(guard.data(),guard.size())||!in.read(reinterpret_cast<char*>(deck.data()),deck.size()*sizeof(NearPlace))||
       !terrain.read(reinterpret_cast<char*>(ground.data()),ground.size()*sizeof(Surface))||
       in.peek()!=EOF||terrain.peek()!=EOF)throw std::runtime_error("incomplete inputs");
    const std::string_view input(argv[4]);int steps=0;
    const auto parsed=std::from_chars(input.begin(),input.end(),steps);
    if(parsed.ec!=std::errc{}||parsed.ptr!=input.end()||steps<=0||steps>1440)throw std::runtime_error("invalid step count");
    live::Analysis analysis(argv[3]);
    Mesoscale simulation(head,analysis,ground,deck);
    simulation.meshAndWind();
    std::fflush(stdout);
    for(int k=0;k<steps;k++)simulation.advance();
    simulation.verify();
    simulation.cover();
    #pragma omp parallel for schedule(static)
    for(int i=0;i<simulation.count;i++)out[i]=simulation.project(i);
    std::ofstream result(argv[5],std::ios::binary);
    if(!result.write(guard.data(),guard.size())||!result.write(reinterpret_cast<char*>(out.data()),out.size()*sizeof(NearPlace))||!result.flush())
        throw std::runtime_error("could not write sky");
}
