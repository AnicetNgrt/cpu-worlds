#pragma once
// Cinder and Pelagos share a rotating chart. Test the actual receiver
// against the finite stellar discs in that chart, including the red
// transmission of rays crossing the molecular limb of Pelagos.
namespace lunarpass {
struct Transit {
    using D=ephemeris::Vector;
    struct Star {
        V position;
        float sine=0.f;
        int visibility=1; // 0 and 1 classify the entire receiver shell
    } beam[2];
    V planet;
    radiometry::AtmosphereTransit neighbours{};
    double date=0.;
    bool prepared=false;
    static constexpr float radius=10.00779f;
    static V vec(D q){return V(float(q.x),float(q.y),float(q.z));}
    void prepare(double solar,bool family=false){
        const auto moon=ephemeris::positionSolar(2,solar);
        const auto stars=ephemeris::starsSolar(solar);
        const auto pair=ephemeris::observe(moon,stars);
        auto local=[&](D v){return moon.local.inverse(v-moon.center)*1.e-6;};
        const D earth=local(ephemeris::positionSolar(0,solar).center);
        planet=vec(earth);
        auto setup=[&](Star& q,D world,D light,double angle){
            q.position=vec(local(world));
            q.sine=radiometry::Transit::sine(float(angle));
            // Include the complete rocky shell, parallax at both ends,
            // source radius and the atmosphere. Only the two penumbra
            // bands require any work at individual surface contacts.
            constexpr double shell=1.60;
            const double axis=light.dot(earth);
            const double transverse=(earth-light*axis).length();
            const double span=shell+(angle+.0001)*(std::abs(axis)+shell);
            const double top=radius+radiometry::GasPath::mixture(0).cap;
            q.visibility=axis<=-shell||transverse>top+span?1:
                         axis>shell&&transverse+span<radius?0:-1;
        };
        setup(beam[0],stars.a,pair.key,pair.mainAngle);
        setup(beam[1],stars.b,pair.amber,pair.amberAngle);
        if(family&&ephemeris::compact()){
            auto& system=neighbours;
            system.key={beam[0].position,float(pair.mainAngle)};
            system.rim={beam[1].position,float(pair.amberAngle)};
            // A ring transit need not obscure the parent disc. Test
            // the entire annulus from every part of the lunar shell.
            // Aurelia stays first for the existing clipped-pupil solve.
            for(int id:{1,3,4}){
                const auto body=ephemeris::positionSolar(id,solar);
                const D centre=local(body.center);
                if(id==1)system.pole=vec(moon.local.inverse(body.local.forward(ephemeris::giant.unit())));
                const float surface=id==1?16.09f:float(radiometry::GasPath::mixture(id).radius);
                auto add=[&](auto& lamp,D d,Star& beam){
                    constexpr double shell=1.60;
                    const double along=centre.dot(d);
                    if(along<=-shell)return;
                    const double width=(id==1?35.:surface+.14)+shell+
                                       (lamp.angle+.0001)*(std::abs(along)+shell);
                    const D offset=centre-d*along;
                    if(offset.dot(offset)>width*width)return;
                    const double pad=shell+(lamp.angle+.0001)*(std::abs(along)+shell);
                    if(along>shell&&offset.length()+pad<surface){
                        beam.visibility=0;
                        lamp.count=0;
                        return;
                    }
                    lamp.body[lamp.count++]={vec(centre),id,surface};
                };
                if(beam[0].visibility)add(system.key,pair.key,beam[0]);
                if(beam[1].visibility)add(system.rim,pair.amber,beam[1]);
            }
            // When a ring and the molecular limb cross the same star,
            // keep Pelagos as an extra clip plane for the ring's pupil.
            // Its displaced bright centroid changes the sampled annulus.
            auto joint=[&](auto& lamp,const Star& receiver){
                if(receiver.visibility<0&&lamp.count)
                    lamp.body[lamp.count++]={planet,0,radius};
            };
            joint(system.key,beam[0]);
            joint(system.rim,beam[1]);
        }
        date=solar;prepared=true;
    }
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
    V jointLight(const Air::Star& lamp,V point)const{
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


    V partial(const Star& q,V up,F altitude)const{
        V site=up*(world[2].radius+altitude*1.e-6f);
        V toSource=norm(q.position-site),center=planet-site;
        F along=dot(center,toSource),away=len(center-toSource*along);
        F width=1.0001f*absF(along)*q.sine;
        auto clear=(along<F(0))|(away>F(radius+.14f)+width);
        if(all(clear))return V(1);
        auto hidden=(along>0)&(away+width<radius);
        if(all(hidden))return V(0);
        F range=len(center),inv=1.f/range;
        V pass=radiometry::GasPath::orbit(0).light(range-radius,away*inv,along*inv,q.sine);
        return sel(clear,V(1),sel(hidden,V(0),pass));
    }
};
inline V transmission(V up,F metres,bool amber=false){
    static const int enabled=[](){
        const char* p="2";
        return p&&(p[0]=='1'||p[0]=='2')&&!p[1]?p[0]-'0':0;
    }();
    if(!enabled||!ephemeris::enabled()||!ephemeris::travelling())return V(1);
    static thread_local Transit state;
    const double date=ephemeris::solarTime();
    if(!state.prepared||state.date!=date)state.prepare(date,enabled==2);
    const auto& beam=state.beam[int(amber)];
    if(enabled==2){
        const auto& lamp=amber?state.neighbours.rim:state.neighbours.key;
        if(lamp.count)return state.jointLight(lamp,up*(world[2].radius+metres*1.e-6f));
    }
    return beam.visibility>=0?V(float(beam.visibility)):state.partial(beam,up,metres);
}
} // namespace lunarpass
