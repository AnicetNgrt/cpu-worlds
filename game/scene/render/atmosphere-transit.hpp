#pragma once
#include "rings.hpp"
#include "sunfield.hpp"
// Account for neighbouring worlds between the binary and the local
// atmosphere. The binary's own occultation is in the ephemeris powers.
// Pressure and molecular samples can have distinct solar times.
namespace peri::radiometry {
struct AtmosphereTransit {
    using D=ephemeris::Vector;
    static constexpr float shell=10.1431f;
    struct Body {V centre;int id;float radius;};
    struct Star {V position;float angle;int count=0;Body body[4];};
    struct Beams {V key,rim;};
    double date=0.;
    bool valid=false;
    V pole;
    Star key,rim;
    static V vec(D q){return V(float(q.x),float(q.y),float(q.z));}
    static bool enabled(){
        static const bool active=[](){
            const char* p="1";
            return p&&*p=='1'&&!p[1];
        }();
        return active&&ephemeris::enabled()&&ephemeris::travelling();
    }
    void prepare(double solar){
        constexpr double radii[]={0.,16.09,1.427683174,14.00772,11.00741};
        const auto receiver=ephemeris::positionSolar(0,solar);
        const auto binary=ephemeris::starsSolar(solar);
        const auto lamps=ephemeris::observe(receiver,binary);
        auto local=[&](D position){return receiver.local.inverse(position-receiver.center)*1.e-6;};
        key={vec(local(binary.a)),float(lamps.mainAngle)};
        rim={vec(local(binary.b)),float(lamps.amberAngle)};
        for(int i=1;i<=4;i++){
            const auto body=ephemeris::positionSolar(i,solar);
            D centre=local(body.center);
            if(i==1)pole=vec(receiver.local.inverse(body.local.forward(ephemeris::giant.unit())));
            auto add=[&](Star& q,D incident){
                // Cover every parcel in the atmospheric shell. Include
                // angular source extent and parallax at the occultor.
                const double r=i==1?34.98:radii[i]+.14;
                const double projection=incident.dot(centre);
                if(projection< -shell-r)return;
                D offset=centre-incident*projection;
                double radius=r+shell+(.0001+q.angle)*(std::abs(projection)+shell);
                if(offset.dot(offset)>radius*radius)return;
                q.body[q.count++]={vec(centre),i,float(radii[i])};
            };
            add(key,lamps.key);add(rim,lamps.amber);
        }
        date=solar;valid=true;
    }
    static const AtmosphereTransit* get(double raw){
        return getAt(ephemeris::solarTime(raw));
    }
    static const AtmosphereTransit* getAt(double solar){
        if(!enabled())return nullptr;
        static thread_local struct History {AtmosphereTransit frame[48];int last=0;} history;
        auto& table=history.frame;
        auto& previous=table[history.last];
        auto active=[](const AtmosphereTransit& q){
            return q.key.count||q.rim.count?&q:nullptr;
        };
        if(previous.valid&&previous.date==solar)return active(previous);
        for(int j=0;j<48;j++){
            if(table[j].valid&&table[j].date==solar)return active(table[history.last=j]);
        }
        history.last=(history.last+1)%48;
        auto& q=table[history.last];q.prepare(solar);
        return active(q);
    }
    static inline V globe(const Body& body,V site,V axis,float angle){
        const float radius=body.radius;
        if(body.id==1||body.id==2){
            F amount=Transit::shadow(site,axis,radius,angle);
            return V(amount,amount,amount);
        }
        // The atmospheric chord of an intervening world can transmit
        // a strongly coloured fraction of a partially covered star.
        F projected=dot(site,axis);
        const float sine=Transit::sine(angle);
        V normal=site-axis*projected;
        F b2=dot(normal,normal);
        float cap=float(GasPath::mixture(body.id).cap);
        auto active=(projected>0)&(b2<sq(1.0001f*(radius+cap+projected*sine)));
        if(!any(active))return V(1);
        F range=len(site),inv=1.f/range;
        V path=GasPath::orbit(body.id).light(range-radius,sqrtF(b2)*inv,projected*inv,sine);
        return sel(active,path,V(1));
    }
    // Integrate the same optical-depth spectrum as the visible ring.
    // The primitive is continuous at the ring edges and across narrow
    // gaps. Average transmission before interpolating illumination.
    struct Curve {
        using Band=ringsim::Spectrum;
        static constexpr int bins=24,n=4096,row=n+1;
        alignas(64) float value[row*(bins+1)]{};
        Curve(){
            const auto& d=Band::get();
            constexpr int m=n*4,start=2*Band::n-2*m;
            for(int j=0;j<=bins;j++){
                double sum=0.,mu=std::max(.0001,double(j*j)/(bins*bins));
                for(int i=0;i<m;i++){
                    unsigned a=d.optical[start+i],b=d.mineral[start+i];
                    double tau=(a&65535u)*(6./65535.)+(b>>16)*(.01/65535.);
                    double area=(a>>16)*(1./65535.);
                    double radius=Band::left+(i+.5)*(Band::span/m);
                    if(radius>=18.94&&radius<=34.98)sum+=area*(1.-std::exp(-tau/mu));
                    if((i+1)%(m/n)==0)value[row*j+(i+1)/(m/n)]=float(sum*(double(n)/m));
                }
            }
        }
        inline F interval(F radius,F width,F slope)const{
            F q=lo(float(bins),sqrtF(absF(slope))*bins),cell=lo(float(bins-1),floorF(q));
            F center=(radius-Band::left)*(n/Band::span);
            I index=toI(cell*row);
            auto at=[&](F x){
                x=hi(0.f,lo(float(n),x));
                F base=lo(float(n-1),floorF(x));
                I i=addi(index,toI(base));
                auto load=[&](int k){
#ifdef __AVX512F__
                    return F(_mm512_i32gather_ps(i,value+k,4));
#else
                    return F(_mm512_i32gather_ps(value+k,i,4));
#endif
                };
                auto line=[&](int t){return mix(load(t),load(t+1),x-base);};
                return mix(line(0),line(row),q-cell);
            };
            F s=hi(.05f,width*(n/Band::span));
            return sat((at(center+s)-at(center-s))/(2.f*s));
        }
    };
    inline F ring(V site,V axis,float angle,V point,const Star& source)const{
        const F slope=dot(axis,pole);
        const F height=dot(site,pole);
        const F along=dot(site,axis);
        const F sine=sqrtF(hi(1.e-10f,1.f-sq(slope)));
        const V transverse=site-axis*along;
        const F u=dot(transverse,pole)/sine;
        const F v2=hi(0.f,dot(transverse,transverse)-u*u);
        const F v=sqrtF(v2);
        // An annulus projects to an ellipse. Bound the perspective cone
        // by the sphere enclosing its furthest point. This remains
        // conservative when the stellar limb crosses the ring plane.
        const F cone=angle*1.0001f*hi(0.f,along+35.f);
        const F wide=hi(1.e-6f,absF(slope));
        const F inner=sq(hi(0.f,absF(u)-cone)/wide)+sq(hi(0.f,v-cone));
        const F outer=sq((absF(u)+cone)/wide)+sq(v+cone);
        const auto support=(along>0)&(inner<sq(35.f))&(outer>sq(18.9f));
        if(!any(support))return 1.f;
        // The narrow direction of the angular image of an annulus is
        // its radial derivative. Align the quadrature with the derivative
        // to retain narrow gaps at all orientations and inclinations.
        V gradient=transverse*sq(slope)+(pole-axis*slope)*dot(transverse,pole);
        V e=gradient*(1.f/sqrtF(hi(1.e-12f,dot(gradient,gradient))));
        V f=cross(axis,e);
        F tilt=dot(pole,e),tilt2=dot(pole,f);
        F majorSite=dot(transverse,e),minorSite=dot(transverse,f);
        static const Curve table;
        F fraction=0;
        F large=smooth(0.11f,0.21f,absF(slope));
        if(any(large>0)){
            F safe=signCopy(hi(.00001f,absF(slope)),slope);
            F radius=sqrtF(v2+sq(u/safe));
            F spread=angle*absF(height/safe);
            F width=spread*sqrtF(v2+sq(u/sq(safe)))/hi(.001f,radius);
            // The opaque limb clips the same source sampled through the
            // ring. A clipped photosphere has a displaced centroid and
            // a reduced anisotropic variance. Integrate both moments over
            // the visible circular segment with linear limb darkening.
            F s=hi(1.e-6f,sqrtF(dot(transverse,transverse)));
            F clear=(s-16.09f)/hi(.00001f,along*angle),normal=majorSite/s;
            // Another world can cover a different portion of the disc
            // while Aurelia itself remains entirely outside. Use the
            // nearest projected occulting limb, including the mean
            // visible altitude of a remote molecular extinction chord.
            for(int j=1;j<source.count;j++){
                const auto& body=source.body[j];
                V screen=body.centre-point;
                F a=dot(screen,axis);
                V offset=screen-axis*a;
                F r=hi(1.e-6f,len(offset));
                float edge=body.radius;
                if(body.id>=3)edge+=GasPath::orbit(body.id).mean.y;
                F x=(r-edge)/hi(.00001f,a*angle);
                auto nearer=(a>0)&(x<clear);
                normal=sel(nearer,dot(offset,e)/r,normal);
                clear=sel(nearer,x,clear);
            }
            if(any((clear<1.f)&support)){
                constexpr float A=Transit::base/Transit::pi,B=Transit::limb;
                constexpr float variance=Transit::base*.25f+2.f*B/15.f;
                F t=lo(1.f,hi(-1.f,clear)),g=sqrtF(hi(0.f,1.f-sq(t)));
                F arc=Transit::arc(-t)*Transit::pi;
                F star=A*(arc+t*g)+(B*.5f)*(2.f/3.f+t*(1.f-sq(t)/3.f));
                F moment=-(g*g*g)*((2.f/3.f)*A+B*.125f*g);
                F along2=A*.25f*(arc-t*g*(1.f-2.f*sq(t)))
                         +(B*.5f)*(2.f/15.f+t*t*t*(1.f/3.f-sq(t)*.2f));
                F cross2=A*((t*g*g*g)/6.f+(arc+t*g)*.25f)
                         +B*.125f*(8.f/15.f+t*(1.f-sq(t)*(2.f/3.f-sq(t)*.2f)));
                F inv=1.f/hi(.00001f,star);
                F m=moment*inv;
                normal=lo(1.f,hi(-1.f,normal));
                F c=normal*m;
                F cov=hi(0.f,(mix(cross2,along2,sq(normal))*inv-sq(c))*(1.f/(Transit::norm*variance)));
                F factor=sqrtF(lo(1.f,cov));
                radius=sel(clear<1.f,radius-width*c,radius);
                width=sel(clear<1.f,width*factor,width);
            }
            // Three projected-disk quadrature widths share the same
            // continuous cumulative transmission at fixed inclination.
            fraction=fraction+table.interval(radius,width*0.419881983927f,slope)*0.147280427460f;
            fraction=fraction+table.interval(radius,width*0.764112291160f,slope)*0.403031120719f;
            fraction=fraction+table.interval(radius,width*0.968001963885f,slope)*0.449688451821f;
            fraction=mask(fraction,support&(height*safe>0));
            if(all(large>.9999999f))return 1.f-sat(fraction);
        }
        auto sample=[&](float x,float a,float b){
            const F cos=1.f-.5f*sq(angle*x);
            const F sin=angle*x;
            const F mu=cos*slope+sin*tilt;
            const F safe=signCopy(hi(.00001f,absF(mu)),mu);
            const F crossing=height/safe;
            const F longitudinal=crossing*cos-along;
            const F lateral=crossing*sin-majorSite;
            const F r=sqrtF(sq(longitudinal)+sq(lateral)+sq(minorSite));
            const F span=angle*absF(crossing)/hi(.001f,r);
            const F perp=sin*longitudinal-cos*lateral;
            const F axial=cos*longitudinal+sin*lateral;
            const F major=perp+axial*(cos*tilt-sin*slope)/safe;
            const F minor=minorSite+axial*tilt2/safe;
            const F width=span*sqrtF(sq(a*major)+sq(b*minor));
            auto valid=support&(crossing>0)&(r>18.94f-width)&(r<34.98f+width)&(absF(longitudinal)<35.f);
            if(!any(valid))return F(0);
            F intercepted=table.interval(r,.5f*width,mu);
            return mask(sat(intercepted),valid);
        };
        F intercepted=0;
        // Projected disk quadrature, including the native limb darkening.
        intercepted=intercepted+sample(0.86602540378f,0.26179938780f,1.00000000000f)*0.06792695356f;
        intercepted=intercepted+sample(0.50000000000f,0.45344984106f,1.73205080757f)*0.25216054977f;
        intercepted=intercepted+sample(0.00000000000f,0.52359877560f,2.00000000000f)*0.35982499334f;
        intercepted=intercepted+sample(-0.50000000000f,0.45344984106f,1.73205080757f)*0.25216054977f;
        intercepted=intercepted+sample(-0.86602540378f,0.26179938780f,1.00000000000f)*0.06792695356f;
        return 1.f-sat(sel(large>.9999999f,fraction,mix(intercepted,fraction,large)));
    }
    inline V light(const Star& star,V point)const{
        if(!star.count)return V(1.f);
        V incident=norm(star.position-point),value(1);
        for(int j=0;j<star.count;j++){
            const Body& body=star.body[j];V site=body.centre-point;
            value=value*globe(body,site,incident,star.angle);
            if(body.id==1&&any(maxComp(value)>0))value=value*ring(site,incident,star.angle,point,star);
        }
        return value;
    }
    inline Beams at(V point)const{return {light(key,point),light(rim,point)};}
    // The existing scalar slab closure is photopic; conserve the Y
    // energy of each beam through coloured remote limb transmission.
    static inline F white(V t){
        constexpr float r=.2126f,g=.7152f*.944f,b=.0722f*.843f;
        return sat((t.x*r+t.y*g+t.z*b)/(r+g+b));
    }
    static inline F red(V t){
        constexpr float r=.2126f*1.33f,g=.7152f*.863f,b=.0722f*.527f;
        return sat((t.x*r+t.y*g+t.z*b)/(r+g+b));
    }
};
}
