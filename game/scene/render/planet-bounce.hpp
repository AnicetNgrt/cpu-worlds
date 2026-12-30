#pragma once
// Inside peri::geo. One indirect bounce from the other large neighbours.
// Pelagos as seen from Cinder has its own full terrain and atmosphere
// quadrature in planetglow.hpp. Pelagos receivers use planet-return.hpp.
namespace planetbounce {
using D=ephemeris::Vector;
struct Disk {
    Vec centre{},flux{},front[3]{};
    float angular=0,invDistance=0,depth[3]{};
    int overlap=0;
};
template<int receiver> struct Sources {
    Disk emitters[4];
    int count=0;
    double date=-1.e35;
    static constexpr int sectors=64;
    static constexpr double pi=.5*ephemeris::tau;
    struct Table {
        double x[sectors],y[sectors];
        Table(){
            for(int j=0;j<sectors;j++){
                double a=2.399963229728653*(j+.5);
                x[j]=std::cos(a);y[j]=std::sin(a);
            }
        }
    };
    static Vec single(D d){return {float(d.x),float(d.y),float(d.z)};}
    void prepare(double solar){
        const auto observer=ephemeris::positionSolar(receiver,solar);
        const auto binary=ephemeris::starsSolar(solar);
        constexpr double albedo[5]={.30,.51,.11,.21,.56};
        constexpr double radius[5]={10.00779,16.115,1.427683174,14.,11.};
        static const Table table;
        D p[5];
        for(int i=0;i<5;i++)
            p[i]=(ephemeris::positionSolar(i,solar).center-observer.center)*1.e-6;
        count=0;
        for(int id=0;id<5;++id){
            if(id==receiver||(receiver==2&&id==0))continue;
            double distance=p[id].length(),r=radius[id],s=r/distance;
            if(distance<=r+2.)continue;
            D view=p[id]*(-1./distance),pole=ephemeris::polar;
            if(std::abs(view.dot(pole))>.94)pole=ephemeris::reference.z;
            D east=view.cross(pole).unit(),north=view.cross(east);
            auto world=ephemeris::positionSolar(id,solar);
            auto pair=ephemeris::observe(world,binary);
            // The incident and return paths can cross a different
            // neighbour. Reject complete passages off the receiver axis.
            struct Lamp {
                D axis;
                D mask[4];
                double angle,through[4];
                int n;
            };
            auto lamp=[&](D d,double angle){
                Lamp q{};
                q.axis=world.local.forward(d);
                q.angle=std::sin(angle);
                for(int k=0;k<5;k++)if(k!=id){
                    D centre=p[k]-p[id];
                    double z=centre.dot(q.axis);
                    if(z<=0)continue;
                    double a=(centre-q.axis*z).length(),w=z*q.angle;
                    if(a>radius[k]+r+w)continue;
                    q.mask[q.n]=centre;
                    q.through[q.n++]=radius[k];
                }
                return q;
            };
            const Lamp main=lamp(pair.key,pair.mainAngle),amber=lamp(pair.amber,pair.amberAngle);
            double area=2.*r*r*(1.-s)/sectors;
            double cell=.74*std::sqrt(area);
            auto power=[&](const Lamp& beam,D normal){
                double visible=std::max(0.,beam.axis.dot(normal));
                if(!visible)return 0.;
                for(int j=0;j<beam.n;j++){
                    D d=beam.mask[j]-normal*r;
                    double z=d.dot(beam.axis),penumbra=z*beam.angle;
                    double limb=(d-beam.axis*z).length()-beam.through[j];
                    double t=std::clamp(.5+.5*limb/std::sqrt(penumbra*penumbra+cell*cell),0.,1.);
                    visible*=t*t*(3.-2.*t);
                }
                return visible;
            };
            // Equal-area cap on the actual sphere. The projected weight
            // includes cos(emission), inverse square distance and 1/pi.
            D moment{};
            double white=0,red=0;
            for(int k=0;k<sectors;k++){
                double z=s+(1.-s)*(k+.5)/sectors;
                D normal=view*z+(east*table.x[k]+north*table.y[k])*std::sqrt(1.-z*z);
                D site=p[id]+normal*r;
                double inv=1./site.length();
                double omega=area*(distance*z-r)*inv*inv*inv;
                double a=omega*power(main,normal)*pair.mainFlux;
                double b=omega*power(amber,normal)*pair.amberFlux;
                white+=a;red+=b;
                moment=moment+site*(inv*(.948*a+.105*b));
            }
            double luma=.948*white+.105*red;
            if(luma<=1.e-11)continue;
            const D axis=moment.unit();
            double extent=std::max(.125*s,std::sqrt(std::max(0.,4.*(1.-moment.length()/luma))));
            D colour=D{1.,.944,.843}*white+D{.112,.0683,.0314}*red;
            auto& out=emitters[count];
            out={};
            out.centre=single(observer.local.inverse(axis)*distance);
            out.flux=single(colour*albedo[id]);
            out.angular=float(extent);out.invDistance=float(1./distance);
            bool covered=false;
            for(int k=0;k<5;++k)if(k!=id&&k!=receiver){
                double z=p[k].dot(axis);
                if(z<=0.||z>=distance)continue;
                double edge=(p[k]-axis*z).length()-radius[k];
                // Extend the original 1.6 Mm Cinder cull by the difference
                // in receiver radii. Keep every possible foreground disk.
                double span=1.6+(radius[receiver]-radius[2])+extent*z;
                if(edge>span)continue;
                if(edge< -span){covered=true;break;}
                out.front[out.overlap]=single(observer.local.inverse(p[k]));
                out.depth[out.overlap++]=float(radius[k]);
            }
            count+=!covered;
        }
        date=solar;
    }
    static const Sources* get(){
        static_assert(receiver==2||receiver==3||receiver==4);
        // Each rotating chart needs its own centre and light directions.
        static const bool enabled=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        if(!enabled||!ephemeris::enabled()||!ephemeris::compact()||!ephemeris::travelling())return nullptr;
        static thread_local Sources lights;
        const double now=ephemeris::solarTime();
        if(lights.date!=now)lights.prepare(now);
        return &lights;
    }
};
using Bundle=Sources<2>;
template<int receiver,class Response>
inline V irradiance(const Sources<receiver>& active,V n,V up,F altitude,Response&& coat){
    V total(0);
    V site=up*(world[receiver].radius+altitude*1.e-6f);
    for(int i=0;i<active.count;++i){
        auto& disk=active.emitters[i];
        V delta=V(disk.centre)-site;
        F inv=1.f/len(delta);
        V ray=delta*inv;
        F horizon=dot(ray,up),mu=dot(ray,n);
        F width=disk.angular,fade=sat(1.f-absF(mu)/width);
        if(!any((horizon>0.f-width)&(mu>0.f-width)))continue;
        F projected=hi(0.f,mu)+.25f*width*sq(fade);
        // The grain-facing half of a disk and the part above the world
        // horizon are correlated. Multiplying two clipped moments removes
        // the same light twice when the grain normal points straight up.
        // On the common tangent coordinate t in [-width,width], integrate
        // (mu+t) over t > max(-horizon,-mu). For oblique facets blend
        // towards independent axes as the tangent correlation falls away.
        F band=lo(horizon,mu)/width;
        F span=sat(.5f+.5f*band);
        F joint=span*hi(0.f,mu+width*(1.f-span));
        F independent=projected*smooth(-1.f,1.f,horizon/width);
        projected=mix(independent,joint,sq(sat(dot(up,n))));
        F open=1.f;
        for(int j=0;j<disk.overlap;++j){
            V offset=V(disk.front[j])-site;
            F z=dot(ray,offset);
            F edge=len(offset-ray*z)-disk.depth[j];
            F half=hi(.00001f,z*width);
            open=open*smooth(-1.f,1.f,edge/half);
        }
        F weight=projected*open*sq(inv/disk.invDistance);
        total=total+V(disk.flux)*(weight*coat(mu,ray));
    }
    return total;
}
} // namespace planetbounce
