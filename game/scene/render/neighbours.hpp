#pragma once
#include "atmosphere-transit.hpp"
namespace peri::radiometry {
// Combine two clipped stellar segments before integrating a ring.
// Sharing this operator keeps the Cinder and outer-world solutions
// on the same angular measure and spectral response.
struct JointTransit {
    using Air=radiometry::AtmosphereTransit;
    // Invert the cumulative light behind a straight stellar limb.
    // The input is the full curved-disc, wavelength-dependent result.
    static F coordinate(F open){
        using S=radiometry::Transit;
        F x=open*2.f-1.f;
        F a=x*(.727f+.273f*sq(x)/(4.f-3.f*sq(x)));
        for(int i=0;i<3;i++){
            F z=sqrtF(hi(0.f,1.f-sq(a)));
            F derivative=S::norm*z*((2.f*S::base/S::pi)+(.5f*S::limb)*z);
            a=lo(1.f,hi(-1.f,a+(open-S::segment(a,0.f))/hi(.00001f,derivative)));
        }
        return a;
    }
    // Flux through a chord x=a from its foot to y. A radial Green
    // field integrates the linear limb-darkening profile over sectors
    // without sampling or sorting the stellar image.
    static F chord(F a,F y){
        using S=radiometry::Transit;
        F c=sqrtF(hi(0.f,1.f-sq(a)));
        y=lo(c,hi(0.f-c,y));
        F z=sqrtF(hi(0.f,sq(c)-sq(y)));
        F t=y/hi(.000001f,c);
        F alpha=S::pi*(.5f-S::arc(t));
        F w=a*y/hi(.000001f,(1.f+c)*(c+z));
        F angle=S::pi*(.5f-S::arc(w/sqrtF(1.f+sq(w))));
        F area=.5f*(y*z+sq(c)*alpha)+alpha;
        return (S::norm/S::pi)*(a*((.5f*S::base)*y+(S::limb/3.f)*area)
                              -(2.f*S::limb/3.f)*angle);
    }
    static F overlap(F p,F q,F cosine){
        using S=radiometry::Transit;
        F a=coordinate(p),b=coordinate(q);
        F bound=hi(0.f,p+q-1.f),full=lo(p,q);
        F separation=hi(0.f,1.f-sq(cosine));
        F inv=1.f/sqrtF(hi(.0000001f,separation));
        F y=(b-a*cosine)*inv,v=(a-b*cosine)*inv;
        F flux=.5f*(p+q-S::arc(cosine))+chord(a,y)+chord(b,v);
        auto crosses=sq(b-a*cosine)<(1.f-sq(a))*separation;
        return sel(crosses,lo(full,hi(bound,flux)),sel(cosine>a*b,full,bound));
    }
    static V solve(const Air& neighbours,const Air::Star& lamp,V point){
        if(lamp.count<2)return neighbours.light(lamp,point);
        V axis=norm(lamp.position-point),value(1),active(0);
        F rings=1;
        for(int i=0;i<lamp.count;i++){
            const auto& body=lamp.body[i];
            V screen=body.centre-point;
            V one=Air::globe(body,screen,axis,lamp.angle);
            V product=value*one;
            if(!any(maxComp(product)>0))return V(0);
            if(body.id==1)rings=neighbours.ring(screen,axis,lamp.angle,point,lamp);
            F amount=one.x+one.y+one.z;
            auto partial=(amount>.000001f)&(amount<2.999999f);
            if(any(partial)){
                V offset=screen-axis*dot(screen,axis);
                F old=value.x+value.y+value.z;
                auto common=partial&(old>.000001f)&(old<2.999999f);
                if(i&&any(common)){
                    F c=dot(active,offset)/sqrtF(hi(1.e-10f,dot(active,active)*dot(offset,offset)));
                    c=lo(1.f,hi(-1.f,c));
                    V corrected(overlap(value.x,one.x,c),overlap(value.y,one.y,c),overlap(value.z,one.z,c));
                    product=sel(common,corrected,product);
                }
                active=sel(partial,offset,active);
            }
            value=product;
        }
        return value*rings;
    }
};
// Planet-centred stellar transport for silicate and ice worlds.
// Position and orbital times are taken from the same observation as
// the visible stellar image. A whole shell may reject a source before
// any atmospheric evaluation. Body centres are in local Mm.
struct Neighbours {
    using D=ephemeris::Vector;
    using Air=AtmosphereTransit;
    using Star=Air::Star;
    using Beams=Air::Beams;
    Air system{};
    bool black[2]{},active=false;
    static V vec(D q){return V(float(q.x),float(q.y),float(q.z));}
    static bool enabled(){
        static const bool on=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        return on&&ephemeris::enabled()&&ephemeris::travelling()&&ephemeris::compact();
    }
    static bool plume(){
        static const bool on=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        return on&&ephemeris::enabled();
    }
    // Existing ash and falling snow represent absorbed solar power
    // in a scalar source term. Preserve its photopic energy through
    // the same spectral transit and binary losses as the sky above.
    static F onParticle(int id,V point){
        F incoming=float(ephemeris::sun().mainFlux);
        if(const auto* local=get(id))
            incoming=incoming*Air::white(local->light(point,false));
        return incoming;
    }
    void prepare(int id,double date){
        const auto observer=ephemeris::positionSolar(id,date);
        const auto binary=ephemeris::starsSolar(date);
        const auto light=ephemeris::observe(observer,binary);
        auto local=[&](D d){return observer.local.inverse(d-observer.center)*1.e-6;};
        system.key={vec(local(binary.a)),float(light.mainAngle)};
        system.rim={vec(local(binary.b)),float(light.amberAngle)};
        const double shell=world[id].radius+(id==1?.2141:.16);
        black[0]=black[1]=false;
        for(int i:{1,0,2,3,4}){
            if(i==id)continue;
            const auto body=ephemeris::positionSolar(i,date);
            const auto center=local(body.center);
            if(i==1)system.pole=vec(observer.local.inverse(body.local.forward(ephemeris::giant.unit())));
            const double radius=i==1?16.09:i==2?1.427683174:GasPath::mixture(i).radius;
            const double outer=i==1?35.:i==2?radius:radius+GasPath::mixture(i).cap;
            auto add=[&](Star& lamp,D axis,bool& closed){
                if(closed)return;
                double z=center.dot(axis);
                if(z<=-shell)return;
                D offset=center-axis*z;
                const double pad=shell+(lamp.angle+.0002)*(std::abs(z)+shell);
                if(offset.dot(offset)>(outer+pad)*(outer+pad))return;
                if(z>shell&&offset.length()+pad<radius){
                    closed=true;lamp.count=0;return;
                }
                lamp.body[lamp.count++]={vec(center),i,float(radius)};
            };
            add(system.key,light.key,black[0]);
            add(system.rim,light.amber,black[1]);
        }
        active=black[0]||black[1]||system.key.count||system.rim.count;
        system.date=date;system.valid=true;
    }
    static inline const Neighbours* get(int id){
        if(!enabled()||unsigned(id-3)>=2u)return nullptr;
        static thread_local Neighbours previous[2];
        auto& table=previous[id-3];
        const double t=ephemeris::solarTime();
        if(!table.system.valid||table.system.date!=t)table.prepare(id,t);
        return table.active?&table:nullptr;
    }
    // Each atmospheric integration advances along a finite ray.
    // Test its entire segment against inscribed and circumscribed
    // shadow volumes, allowing for the finite distance of each lamp.
    // A component is constant only if all lanes give a definite sign.
    inline bool column(V centre,F span,bool secondary,F& constant)const{
        const Star& lamp=secondary?system.rim:system.key;
        if(black[secondary]){constant=0;return true;}
        if(!lamp.count){constant=1;return true;}
        const V axis=lamp.position-centre;
        const F distance=len(axis);
        const V d=axis*(1.f/distance);
        const F radius=span*.501f+.0002f;
        const F motion=radius/hi(.001f,distance-radius)+.000008f;
        F visible=1.f,closed=0.f;
        for(int i=0;i<lamp.count;i++){
            const auto& body=lamp.body[i];
            const V site=body.centre-centre;
            const F length=len(site);
            const F along=dot(site,d);
            const F away=len(site-d*along);
            // Shift of the source axis over this column. The guard
            // also encloses roundoff in the endpoint interpolation.
            const F spatial=radius+motion*length+.0025f;
            const F beam=lamp.angle*1.0002f*(length+radius);
            const F margin=spatial+beam;
            auto dark=(along>spatial)&(away+margin<body.radius);
            closed=sel(dark,1.f,closed);
            // A ring can intercept the source well outside the planet.
            // Bound its rectangular projected support by sqrt(2)
            // times the cone through its farthest point.
            const float edge=body.id==1?35.f:body.id==2?body.radius:
                             body.radius+float(GasPath::mixture(body.id).cap);
            F guard=body.id==1?spatial+(1.417f*lamp.angle)*(length+radius+35.f):margin;
            auto clear=(along<0.f-spatial)|(away>edge+guard);
            visible=sel(clear,visible,0.f);
        }
        constant=visible;
        return all(visible+closed>.5f);
    }

    inline V light(V point,bool second)const{
        if(black[second])return V(0);
        const auto& lamp=second?system.rim:system.key;
        return JointTransit::solve(system,lamp,point);
    }
    inline Beams at(V point)const{return {light(point,false),light(point,true)};}
};
} // namespace peri::radiometry
