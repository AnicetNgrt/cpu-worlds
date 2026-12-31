#pragma once
#include "parts.hpp"
#include "rings.hpp"
#include "particulate.hpp"
#include <memory>
#include <utility>
#include <cstring>

namespace peri {
// Orthographic projection of the mantle normal to the key star.
// Each projected coordinate already includes the body stretch. The
// coefficients follow the same two rotation angles as a direct hit.
struct FloeCast {
    Vec a{},b{};
    float opacity=0;
    float centerU=0,centerV=0;
    float eyeLayer=0;
    static bool clip(){
        static const bool on=[](){
            const char* text="1";
            return text&&*text=='1'&&!text[1];
        }();
        return on;
    }
    static bool enabled(){
        static const bool on=[](){
            const char* text="1";
            return text&&*text=='1';
        }();
        return on;
    }
    template<class Rock> void prepare(const Rock& body,ringsim::D star,double elevation,double eye=0){
        eyeLayer=float(std::clamp(eye/ringsim::iceHalf,-1.,1.));
        using ringsim::D;
        const Vec strain=body.bed.width>0?body.bed.metric:Vec{.983f+.30f*body.tilt,
                              1.03f+1.45f*(.823f-body.stretch),1.187f+.366f*body.tilt};
        D x=D(body.c*body.tx,body.ty,body.s*body.tx)*strain.x;
        D y=D(-body.c*body.ty,body.tx,-body.s*body.ty)*strain.y;
        D z=D(-body.s,0,body.c)*strain.z;
        if(body.bed.width>0){
            x=D(body.bed.frameX)*strain.x;
            y=D(body.bed.frameY)*strain.y;
            z=D(body.bed.frameZ)*strain.z;
        }
        D w=D(x.dp(star),y.dp(star),z.dp(star)).unit();
        D u=w.cp(std::abs(w.z)<.83?D(0,0,1):D(0,1,0)).unit(),v=w.cp(u);
        a=(x*u.x+y*u.y+z*u.z).f();
        b=(x*v.x+y*v.y+z*v.z).f();
        if(body.bed.width>0){
            // Project the same cleavage planes onto the stellar pupil.
            // A support cut on a unit sphere leaves a circular section.
            // Its centre and radius give the extrema of each shadow axis.
            const auto& g=body.bed;
            auto support=[&](D axis){
                D world(axis.x*strain.x,axis.y*strain.y,axis.z*strain.z);
                double extent=std::max(.821,world.dp(D(g.knob))+g.knobSize*world.length());
                auto plane=[&](Vec normal,double lower,double upper){
                    D m(normal.x/strain.x,normal.y/strain.y,normal.z/strain.z);
                    double d=m.dp(axis);
                    double limit=d>0?upper:lower;
                    double radius=.821;
                    if(std::abs(d)*radius<=limit)return;
                    double scale=m.dp(m);
                    double chord=std::sqrt(std::max(0.,(scale-d*d)*(scale*radius*radius-limit*limit)));
                    extent=std::min(extent,(std::abs(d)*limit+chord)/scale);
                };
                plane(g.principal,g.width+g.shift,g.width-g.shift);
                plane(g.slip,g.slope-g.offset,g.slope+g.offset);
                plane(g.left,2.,g.edge);
                plane(g.right,2.,g.heel);
                return std::min(extent,.972*world.length());
            };
            auto pair=[&](D axis){
                double l=support(axis*(-1.)),r=support(axis);
                return std::pair<double,double>(.5*(l+r),.5*(r-l));
            };
            auto [ru,cu]=pair(u);
            auto [rv,cv]=pair(v);
            // Diagonal support also resolves inclined cuts.
            auto [rp,cp]=pair((u+v)*.7071067811865475);
            auto [rn,cn]=pair((u-v)*.7071067811865475);
            cu=.5*cu+.3535533905932738*(cp+cn);
            cv=.5*cv+.3535533905932738*(cp-cn);
            double rho=std::clamp(.5*(rp*rp-rn*rn)/(ru*rv),-.48,.48);
            const double area=1.029000;
            double ku=.77/(ru*area),kv=.77/(rv*area*std::sqrt(1.-rho*rho));
            double shift=rho*rv/ru;
            D normalU(a),normalV(b);
            D p=normalU*ku,q=(normalV-normalU*shift)*kv;
            centerU=float(1.000000*cu*ku*body.radius);
            centerV=float(1.000000*(cv-cu*shift)*kv*body.radius);
            // The fitted ellipse must remain inside the original
            // bounding sphere. Invert the projected Gram matrix and
            // bound the radial and translated support independently.
            const double pp=p.dp(p),qq=q.dp(q),pq=p.dp(q);
            const double inverse=1./(pp*qq-pq*pq);
            const double maxEigen=.5*(pp+qq+std::sqrt((pp-qq)*(pp-qq)+4*pq*pq))*inverse;
            double du=centerU/body.radius,dv=centerV/body.radius;
            double cx=(qq*du-pq*dv)*inverse,cy=(pp*dv-pq*du)*inverse;
            double r2=cx*du+cy*dv+1.54*std::sqrt(cx*cx+cy*cy)+(.77*.77)*maxEigen;
            double guard=std::sqrt(std::max(1.,r2/(.971*.971)));
            a=(p*guard).f();
            b=(q*guard).f();
        }
        // Direct transfer to a single through-column is not a suitable
        // proxy for the many scattering paths at very low incidence.
        float t=std::clamp(float((std::abs(elevation)-.08)/.05),0.f,1.f);
        opacity=body.alpha*t*t*(3-2*t);
    }
    template<class Rock> inline F integrate(const Rock& rock,V point,F width,V d,F cosine)const{
        V offset=V(rock.center)-point;
        F along=dot(offset,key());
        const float radius=.77f*rock.radius;
        F cone=hi(.036f*radius,rock.softness+.74f*width);
        F u=dot(offset,V(a))+centerU,v=dot(offset,V(b))+centerV;
        F dx=dot(d,V(a)),dy=dot(d,V(b));
        F rate=sq(dx)+sq(dy);
        F approach=u*dx+v*dy;
        // Projected impact perpendicular to the sweep through the bed.
        F cross2=sq(u*dy-v*dx)/hi(1.e-16f,rate);
        F impact=sqrtF(cross2);
        F soften=ease(sat(.5f+(radius-impact)*(.5f/cone)));
        if(!any((soften>0)&(along>-radius-ringsim::iceHalf)))return 1;
        // The chord endpoints are expressed in units of slab half-height.
        // Integrate the same parabolic density as the optical column.
        // A finite angular source broadens the kernel along the sweep.
        F chord=sqrtF(hi(0,sq(radius)-lo(cross2,sq(hi(0,radius-cone*.38f)))));
        F mu=hi(1.e-7f,absF(cosine));
        F inv=mu/sqrtF(sq(ringsim::iceHalf)*rate+sq(mu*cone));
        F center=approach/sqrtF(hi(1.e-16f,rate))*inv;
        F span=chord*inv;
        // The camera path begins at the eye. A receding ray uses
        // the eye as its origin after the equator hit clamps to zero.
        // Recover that displacement for the optical depth integral.
        F startZ=clip()?signCopy(1,cosine)*eyeLayer:F(-1);
        F entered=ease(.5f+.5f*startZ);
        center=center+hi(0,startZ);
        F end=ease(sat(.5f+.5f*(center+span)));
        F start=ease(sat(.5f+.5f*(center-span)));
        F volume=soften*hi(0,end-hi(start,entered));
        F disk=ease(sat(.5f+(radius-sqrtF(sq(u)+sq(v)))*(.5f/cone)));
        F moving=smooth(.000001f,.000025f,rate);
        F coverage=mix(disk*(1-entered),volume,moving);
        return 1-opacity*coverage*sat(.5f+along/(2*radius));
    }
};

// Ray from a visible mantle contact through the thin, parabolic ice
// bed. Light below and above the equator can come from different
// parts of a finite star when its centre coincides with the ring.
struct FloeSun {
    struct Path {
        float power=0,farDepth=0;
        float opening=0,split=0,faint=0;
        F flux(F elevation,F span,F slant)const{
            if(power<=0)return F(0);
            if(!any(slant>0))return F(power);
            constexpr float H=ringsim::iceHalf;
            auto at=[&](F z){
                const F fraction=ease(sat(.5f-z*(.5f/H)));
                return ringsim::expNeg(slant*fraction);
            };
            F one=at(elevation);
            if(!any((absF(elevation)<H+span)&(span>1.e-9f)))return power*one;
            // Outside the bed all rays are open or pass the full column.
            // Inside, only the upper portion where tau<12 matters for
            // an optically thick path. ease(u)>=u^2 on [0,1].
            F cap=lo(1.f,sqrtF(12.f/hi(1.f,slant)));
            const F loBound=elevation-span,hiBound=elevation+span;
            F from=lo(hiBound,hi(loBound,H*(1.f-2.f*cap)));
            F to=hi(from,lo(hiBound,H));
            const F mid=(from+to)*.5f,half=(to-from)*.5f;
            F sum=(from-loBound)*ringsim::expNeg(slant)+(hiBound-to);
            F u=half*.7745966692f;
            sum=sum+half*((8.f/9)*at(mid)+(5.f/9)*(at(mid-u)+at(mid+u)));
            F integrated=sat(sum/hi(2*span,1.e-11f));
            const F cone=sel(absF(elevation)<H+span,integrated,one);
            return power*mix(one,cone,smooth(.00000004f,.00000012f,span));
        }
    };
    Path north,south;
    float returnNorth=0,returnSouth=0;
    F returned(F above,F facing)const{
        return above*returnNorth*(1-facing)+(1-above)*returnSouth*facing;
    }
    F received(F location,F span,V offset,V radial,V star,double center)const{
        auto side=[&](const Path& path,F h)->F {
            if(path.power<=0)return F(0);
            if(!any(h<span+ringsim::iceHalf))return F(path.power);
            auto ray=[&](float reciprocal){
                // Project the contact onto the local ring column. Keep
                // sub-metre displacements separate from the planetary radius.
                // A grazing source spans many cells. Return smoothly to the
                // finite, disc-averaged footprint for those longer paths.
                // The mass left after an interior cut is q^2(3-2q).
                // Project its conditional first moment, (2q-1.5q^2)/(3-2q).
                constexpr float H=ringsim::iceHalf;
                const F q=sat(.5f-h*(.5f/H));
                const F mean=q*(2.f-1.5f*q)/(3.f-2.f*q);
                const F length=hi(0,(H*(1-2*mean)-h)*reciprocal);
                const V delta=offset+star*lo(.032f,length);
                const F radialShift=dot(delta,radial);
                F dr=radialShift+(dot(delta,delta)-radialShift*radialShift)*float(.5/center);
                F depth=path.farDepth*reciprocal;
                if(center>=18.81&&center<=35.19){
                    F tau=ringsim::Spectrum::get().local(center,hi(-.05f,lo(.05f,dr))).tau;
                    if(reciprocal>13.f){
                        const F across=(1.34f*H*reciprocal)*q*absF(dot(star,radial));
                        const F broad=smooth(.00015f,.00062f,across);
                        if(any(broad>0)){
                            auto blur=ringsim::Spectrum::get().read(float(center)+dr,across);
                            tau=mix(tau,blur.tau*blur.area,broad);
                        }
                    }
                    depth=mix(tau*reciprocal,depth,smooth(.005f,.032f,length));
                }
                if(path.faint>0&&reciprocal>70.f){
                    // In a narrow gap the shadow can cross multiple
                    // ringlets before reaching the detector contact.
                    F sum=0;
                    const F across=(.34f*H*reciprocal)*q*absF(dot(star,radial));
                    auto moment=[&](float x,float w){
                        F z=H*(1-2*x*q);
                        V point=offset+star*lo(7.f,hi(0,(z-h)*reciprocal));
                        F r=sqrtF(float(center*center)+dot(point,point)+float(2.*center)*dot(point,radial));
                        auto C=ringsim::Spectrum::get().read(r,across);
                        sum=sum+(6.f*w*x)*(1-x*q)*C.tau*C.area;
                    };
                    moment(.06943184f,.17392742f);
                    moment(.33000948f,.32607258f);
                    moment(.66999052f,.32607258f);
                    moment(.93056816f,.17392742f);
                    F phase=path.faint*smooth(70.f,200.f,F(reciprocal));
                    depth=mix(depth,reciprocal*sum/(3-2*q),phase);
                }
                return path.flux(h,span,depth);
            };
            // Across the equinox both stellar limbs can illuminate the
            // same bed. Match the first two moments on each visible side.
            const float mu=path.opening;
            if(path.split==0)return ray(1.f/mu);
            return .5f*(ray(1.f/(mu-path.split))+ray(1.f/(mu+path.split)));
        };
        return side(north,location)+side(south,-location);
    }
    void prepare(ringsim::D point,ringsim::D star,double h,double incidence,
                 double radius,double width,double direct,double opacity,double ice){
        const double vertical=radius*std::sqrt(std::max(0.,1.-incidence*incidence));
        double upper=incidence>=0?1.:0.,first=0;
        if(std::abs(incidence)<vertical){
            double u=incidence/vertical,r=std::sqrt(1.-u*u);
            upper=.5+(std::asin(u)+u*r)*(2./ringsim::twoPi);
            first=vertical*r*r*r*(4./(3.*ringsim::twoPi));
        }
        auto solve=[&](Path& path,double weight,double side){
            if(weight<1.e-9||direct<=0)return;
            double mu=std::max(1.e-6,side*incidence+first/weight);
            double distance=std::max(0.,-side*h/mu);
            const double projected=(point+star*distance).length();
            double block=ringsim::Spectrum::get().occupation(projected,width+2.*distance*radius);
            path.power=float(weight*direct);
            path.opening=float(mu);
            // Only low optical depths can transmit a grazing beam
            // over many radial cells. Blend in full column quadrature
            // as it crosses these transparent gaps.
            path.faint=float(std::clamp((.032-opacity)*55.,0.,1.));
            if(mu<6.*vertical){
                double k=std::clamp(side*incidence/vertical,-1.,1.);
                double second=.25*weight-k*std::pow(std::max(0.,1.-k*k),1.5)/ringsim::twoPi;
                double variance=std::max(0.,vertical*vertical*second/weight-std::pow(first/weight,2));
                double fade=std::clamp((6.-mu/vertical)*.5,0.,1.);
                path.split=float(std::min(.90*mu,std::sqrt(variance)*fade*fade*(3.-2.*fade)));
            }
            path.farDepth=float(-std::log(std::max(.0001,1.-block)));
            // Along each vertical column, a finite incident flux is
            // split into reflected and transmitted diffuse light.
            double albedo=.519+.399*ice;
            double depth=-std::log(std::max(.0001,1.-opacity));
            double returnFlux=path.power*mu*albedo*(1.-std::exp(-depth/mu));
            double escape=.5*std::exp(-depth*std::sqrt(3.*(1.-albedo)));
            double adjacent=(side>0?1.-escape:escape)*returnFlux;
            returnNorth+=float(adjacent);
            returnSouth+=float(returnFlux-adjacent);
        };
        solve(north,upper,1.);
        solve(south,1.-upper,-1.);
    }
};

struct FloeLamp {
    FloeSun primary,companion;
    float height=0;
    bool active=false;
    Vec center{};
    float radius=0,planet=0;
    double radial=0;
    static bool enabled(){
        static const bool on=[](){
            const char* text="1";
            return text&&*text=='1'&&!text[1];
        }();
        return on;
    }
};

// Damage belongs to the orbiting fragment. Generate the family of
// cleavage planes in its material frame, before projecting either the
// illuminated and dark faces or their silhouettes.
struct Cleavage {
    Vec principal,slip,left,right,knob,scar,metric,frameX,frameY,frameZ;
    float width,shift,offset,slope,edge,heel,scarSize,knobSize,vein;
    static bool enabled(){
        static const bool on=[](){
            const char *s="1";
            return s&&*s=='1'&&!s[1];
        }();
        return on;
    }
    static uint32_t mixBits(uint32_t x){
        x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;return x^(x>>16);
    }
    template<class Rock> void prepare(Rock& f,bool companion,double seconds,double guiding=25.){
        using ringsim::D;
        // The tint and support radius are immutable both in the
        // independent Kepler belts and along the shepherd corridor.
        uint32_t state=mixBits(uint32_t(f.shade*16777216.f)^mixBits(uint32_t(f.radius*1.e10f)));
        auto rnd=[&](){state=mixBits(state+0x9e3779b9u);return float(state>>8)*0x1p-24f;};
        auto unit=[&](){
            double z=2.*rnd()-1.,phi=ringsim::twoPi*rnd(),r=std::sqrt(std::max(0.,1.-z*z));
            return D(r*std::cos(phi),r*std::sin(phi),z);
        };
        if(companion){
            f.tilt=rnd()*.53f-.24f;
            f.stretch=rnd()*.21f+.571f;
            double roll=ringsim::twoPi*rnd();
            f.tx=float(std::cos(roll));f.ty=float(std::sin(roll));
            double spin=(.007+.017*rnd())*std::sqrt(.000024/f.radius);
            double angle=std::atan2(double(f.s),double(f.c))+(spin-.017)*seconds;
            f.c=float(std::cos(angle));f.s=float(std::sin(angle));
        }
        D n=unit();
        D cross=n.cp(std::abs(n.z)<.83?D(0,0,1):D(0,1,0)).unit();
        double strike=ringsim::twoPi*rnd();
        D t=cross*std::cos(strike)+n.cp(cross)*std::sin(strike);
        D u=n.cp(t);
        float damage=rnd(),bedding=rnd(),rim=rnd();
        D secondary=(t+n*(1.18*bedding-.59)+u*(.65*rim-.325)).unit();
        D breaker=(u+t*(1.03*damage-.515)+n*(.75*rim-.48)).unit();
        D bevel=(t*(-.35-.65*rim)-u*(.35+.65*damage)+n*(1.77*bedding-.885)).unit();
        principal=n.f();slip=secondary.f();left=breaker.f();right=bevel.f();
        // Differential gravity relative to self-gravity scales as a^-3.
        // Set the inherited split at the guiding orbit, so an epicycle
        // cannot flex a rigid chip. The shepherds straddle radius 25.
        float ratio=float(25./guiding),load=ratio*ratio*ratio-1;
        width=.489f+.302f*rnd()-.051f*load;
        shift=(.530f-.080f*load)*(damage-.5f);
        offset=.325f*(bedding-.5f);
        slope=0.57700f+.283f*rnd();
        edge=0.51600f+.32f*rnd();
        heel=0.55600f+.30f*rnd();
        D knobAxis=unit();
        knob=(knobAxis*(.271+.268*rnd())).f();
        knobSize=.213f+.243f*rnd();
        // Seat the impact bowl on the displaced positive face. Its
        // depth is 30-58% of the cutter radius before mantle relief.
        scarSize=damage<.51f?0:.092f+.503f*(damage-.51f);
        scar=(n*(width-shift+scarSize*(.42+.28*rim))+t*(.33*bedding-.165)).f();
        vein=.08f-.36f*damage+.33f*(rnd()-.5f);
        // Opposed compression and extension preserve the unfaulted
        // volume. The same strain determines projection and shadow.
        float axial=1.f+0.29000f*(2*rnd()-1);
        float lateral=1.f+0.22620f*(2*rnd()-1);
        float radial=1/(axial*lateral);
        constexpr float scale=0.992500f;
        metric={(.983f+.30f*f.tilt)*(axial*scale),
                (1.03f+1.45f*(.823f-f.stretch))*(lateral*scale),
                (1.187f+.366f*f.tilt)*(radial*scale)};
        auto limit=[](float& high,float& low){if(low<.795f){high*=low/.795f;low=.795f;}};
        limit(metric.y,metric.x);
        limit(metric.z,metric.y);
        limit(metric.x,metric.z);
        // Keep angular momentum attached to the same body. Rotate
        // about its own pole and preserve handedness at every phase.
        D axis=unit();
        D meridian=axis.cp(std::abs(axis.z)<.83?D(0,0,1):D(1,0,0)).unit();
        D side=meridian.cp(axis),major=meridian*f.c+side*f.s;
        frameX=(major*f.tx+axis*f.ty).f();
        frameY=(axis*f.tx-major*f.ty).f();
        frameZ=(side*f.c-meridian*f.s).f();
    }
};

struct Floe {
    Bounds screen,umbra;
    Vec center;
    float radius,c,s,tilt,stretch,shade,tx,ty,direct,alpha,softness,fill=0,glow=0,ice=.71f;
    FloeCast cast{};
    Cleavage bed{};
    FloeLamp lamp{};
    float dim=.19f;
};
// Keplerian streamlines are indexed by semimajor axis and cyclic sector.
// Each cell follows a bounded epicycle about its own guiding centre. Stable
// IDs survive crossing a sector, camera movement, and changes of pixel size.
struct Belt {
    static constexpr int bins=512, capacity=4096;
    int count=0;
    struct Rows {
        int n[bins];
        uint16_t list[bins][capacity];
    };
    int* n;
    uint16_t (*list)[capacity];
    Floe rocks[capacity];
    ringsim::LocalShadow casters;
    Camera camera{};
    static uint32_t scramble(uint32_t x){
        x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;return x^(x>>16);
    }
    static float curve(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
    static float density(const ringsim::Ring& model){
        double r=model.radial;
        const auto& aim=model.aim;
        // The same three fades for the eye that sees this picture without zoom.
        if(aim.zoom>1.)return std::max(curve(float((3.11-std::abs(model.height))/.95))*curve(float((r-16.05)/1.82))*curve(float((38.15-r)/1.82)),
                                       curve(float((3.11-aim.far/aim.zoom)/.95)));
        return curve(float((3.11-std::abs(model.height))/.95))
              *curve(float((r-16.05)/1.82))*curve(float((38.15-r)/1.82));
    }
    static float abundance(double r,double width=.002){
        if(r<ringsim::innerRadius||r>ringsim::outerRadius)return 0;
        return std::min(.97f,1.43f*ringsim::Spectrum::get().occupation(r,width));
    }
    IN_GIANT void reset(const Camera& c,const ringsim::Ring& model,float density)
#ifdef PART_GIANT
    {
        using namespace ringsim;
        camera=c;count=0;
        Camera view=c;view.pos={0,0,0};
        D z=model.axis,x=model.ex,y=model.ey;
        D basis=z.cp(D(0,1,0)).unit();
        auto& lights=model.stellar;
        D star(lights.key.x,lights.key.y,lights.key.z);
        D amber(lights.amber.x,lights.amber.y,lights.amber.z);
        double slope=z.dp(star);
        casters.setup(model.physical&&std::abs(model.height)<.00012,
                      D(star.dp(x),star.dp(y),star.dp(z)),float(lights.mainAngle));
        double inclination=std::copysign(std::max(.08,std::abs(slope)),slope);
        auto illuminate=[&](Floe& piece,D pos,double h,double width,double originRadius){
            Spectrum::get().occupation(originRadius,width,&piece.ice);
            double surrounding=0;
            // Skip shadow-only and unresolved fragments. A covered
            // ray in the detailed branch passes within 1.17 radii of
            // the centreline. Allow two radii for rounding at the limb.
            const auto& b=piece.screen;
            if(FloeLamp::enabled()&&b.x1>0&&b.x0<c.w&&b.y1>0&&b.y0<c.h&&
               D(piece.center).dp(c.forward)<piece.radius*(2.+.24*c.h/(2*c.tanHalf))){
                piece.lamp.active=true;
                piece.lamp.height=float(h);
                surrounding=Spectrum::get().occupation(pos.length(),width+2.*std::abs(h));
                D toward=pos*(-1./pos.length());
                double phase=std::clamp(toward.dp(star),-1.,1.);
                double light=(std::sqrt(1.-phase*phase)+(twoPi*.5-std::acos(phase))*phase)*(2./twoPi);
                piece.lamp.center=toward.f();
                piece.lamp.radius=16.f/float(pos.length());
                piece.lamp.radial=pos.length();
                piece.lamp.planet=float((.019+.083*light*lights.mainFlux)*piece.lamp.radius*piece.lamp.radius);
            }
            auto radiance=[&](D l,double flux,double aperture,FloeSun& lamp){
                double near=std::max(0.,-pos.dp(l));
                double pen=.081+near*aperture;
                double miss=(pos+l*near).length()-16.05;
                double direct=curve(float(.5+.5*miss/pen))*flux;
                double inc=z.dp(l);
                if(piece.lamp.active)lamp.prepare(pos,l,h,inc,aperture,width,direct,surrounding,piece.ice);
                if(h*std::copysign(1.,inc)<piece.radius&&std::abs(inc)>1.e-6){
                    D at=pos-l*(h/inc);
                    double block=Spectrum::get().occupation(at.length(),width);
                    double area=curve(float(.5-.5*std::copysign(1.,inc)*h/piece.radius));
                    direct*=1.-area*(1.-std::pow(std::max(.0001,1.-block),1./std::abs(inc)));
                }
                return float(direct);
            };
            if(FloeCast::enabled())piece.cast.prepare(piece,star,slope,model.height);
            piece.direct=radiance(star,lights.mainFlux,lights.mainAngle,piece.lamp.primary);
            piece.fill=radiance(amber,.112*lights.amberFlux,lights.amberAngle,piece.lamp.companion);
            piece.glow=float(.008+.091*std::max(0.,.5-.5*pos.dp(star)/pos.length()));
        };
        // Project geometry in units of its own support radius. The usual
        // near-plane tolerance is 100 metres in planetary coordinates,
        // enough to expand a pebble's conservative bound to a whole image.
        double halfY=c.tanHalf,halfX=halfY*c.w/c.h;
        double gx=std::sqrt(1.+halfX*halfX),gy=std::sqrt(1.+halfY*halfY);
        auto localBounds=[&](D delta,double radius){
            D v=delta*(1./radius);
            double forward=v.dp(c.forward);
            double pad=.009*std::max(1.,forward);
            if(std::abs(v.dp(c.right))>halfX*forward+gx+pad||
               std::abs(v.dp(c.up))>halfY*forward+gy+pad)
                return Bounds{count,0,0,0,0,0};
            return project(view,count,v.f(),1.f);
        };
        for(int i=0;i<model.shepherds.count;++i){
            const auto& moon=model.shepherds.sample[i];
            if(moon.coverage<.0001f)continue;
            D relative=moon.center;
            float rad=moon.radius;
            casters.add({moon.along,moon.across,moon.height-model.height},rad,moon.coverage*density);
            float penumbra=float(std::abs(moon.height/inclination)*lights.mainAngle);
            Bounds b=localBounds(relative,rad);
            D shadow=relative-star*(moon.height/inclination);
            Bounds mask=localBounds(shadow,(rad+penumbra+(FloeCast::enabled()?iceHalf:0))/std::abs(inclination));
            if(std::copysign(1.,slope)*moon.height<-rad-(FloeCast::enabled()?iceHalf:0)||std::abs(slope)<.08)mask.y1=0;
            auto off=[&](const Bounds& b){return b.x1<0||b.x0>=c.w||b.y0>=c.h||b.y1<=0;};
            if(off(b)&&off(mask))continue;
            D pos=model.origin+relative;
            float tilt=moon.tint*.53f-.24f,stretch=moon.tint*.21f+.571f;
            float roll=4.13f*moon.tint;
            rocks[count++]={b,mask,relative.f(),rad,float(std::cos(moon.angle)),float(std::sin(moon.angle)),
                tilt,stretch,moon.tint,std::cos(roll),std::sin(roll),0,moon.coverage*density,penumbra};
            if(model.aim.zoom>1.)rocks[count-1].dim=float(.19/model.aim.zoom);
            if(Cleavage::enabled())rocks[count-1].bed.prepare(rocks[count-1],true,model.time);
            illuminate(rocks[count-1],pos,moon.height,2*rad,pos.length());
        }
        double theta=std::atan2(x.dp(z.cp(basis)),x.dp(basis));
        double r=model.radial,h=model.height;
        double stride=.224;
        const auto& aim=model.aim;
        const bool zoomed=aim.zoom>1.;
        // At a flat angle the picture covers a longer piece of the ring.
        const int wide=zoomed?std::min(40,int(std::ceil(14./std::max(.05,aim.sine)))):14;
        for(int layer=0;layer<11;layer++,stride/=3.75){
            const double plain=13.25*stride,range=plain*aim.zoom;
            if(zoomed?std::min(std::abs(h)/aim.zoom,aim.far/aim.zoom)>plain+.34*stride:std::abs(h)>range+.34*stride)break;
            const int32_t own=int32_t(std::floor(r/stride));
            // First the cells around the eye, then those the zoomed picture shows.
            for(int part=0;part<(zoomed?2:1);part++){
            if(zoomed&&!part&&std::abs(h)>plain+.34*stride)continue;
            const int half=part?wide:14;
            int32_t band=part?int32_t(std::floor(aim.radius/stride)):own;
            for(int32_t i=band-half;i<=band+half;i++){
                uint32_t segment=scramble(893679u*uint32_t(i)+109087u*unsigned(layer)+1321u);
                double a=(i+.263+.474*(segment>>8)*(1./16777216.))*stride;
                float fraction=abundance(a,.23*stride);
                if(fraction<=0)continue;
                double travel=omega(a)*model.time;
                int64_t sectors=int64_t(std::round(twoPi*a/stride));
                double delta=twoPi/sectors;
                double near=std::remainder(theta-travel,twoPi)/delta;
                const int64_t mine=int64_t(std::floor(near));
                int64_t j0=part?int64_t(std::floor(near+aim.turn/delta)):mine;
                for(int64_t j=j0-half;j<=j0+half;j++){
                    if(part&&std::abs(h)<=plain+.34*stride&&std::abs(i-own)<=14&&std::abs(j-mine)<=14)continue;
                    int64_t index=j<0?j+sectors:(j>=sectors?j-sectors:j);
                    uint32_t state=scramble(segment+512683u*uint32_t(index));
                    auto random=[&](){state=scramble(state+27183u);return float(state>>8)*(1.f/16777216.f);};
                    if(random()>fraction*(layer==0?.55f:layer==1?.78f:1.f))continue;
                    float size=random();
                    double radius=(.042+.161*size*size*size)*stride;
                    if(layer<2)radius*=.79;
                    double amp=stride*(.037+.103*random());
                    double vertical=std::min(.48*stride,.000263+.064*stride)*(.28+.72*random());
                    // The swept sphere stays outside the shepherd corridor.
                    double edge=std::abs(a-25)-amp-radius;
                    if(vertical+radius>std::min(.038,1.08*(edge-.000045)))continue;
                    double phase=random()*twoPi+travel;
                    double u=a+amp*std::cos(phase);
                    double da=(double(j)-near+.18+.64*random())*delta-2.*amp*std::sin(phase)/a;
                    double elevation=vertical*std::sin(phase+twoPi*random());
                    double dx=u*std::cos(da)-r,dy=u*std::sin(da);
                    double length=std::sqrt(dx*dx+dy*dy+(elevation-h)*(elevation-h));
                    if(length>=range||length<.82*radius)continue;
                    float alpha=density*curve(float((length/radius-.82)/.19))*(zoomed?std::max(curve(float((plain-length)/(.36*plain))),
                                         curve(float((range-length)/(.36*range)))*curve(float((half-1.-std::max(std::abs(u-aim.radius),std::abs(std::remainder(da-aim.turn,twoPi))*u)/stride)*(1./(.36*half))))):
                                       curve(float((range-length)/(.36*range))))
                              *curve(float((radius*c.h/(2*c.tanHalf*length)-.22)*1.71));
                    if(alpha<=.0001f)continue;
                    casters.add({dx,dy,elevation-h},radius,alpha);
                    D relative=x*dx+y*dy+z*(elevation-h);
                    float penumbra=float(std::abs(elevation/inclination)*lights.mainAngle);
                    float rad=float(radius);
                    Bounds b=localBounds(relative,rad);
                    D shadow=relative-star*(elevation/inclination);
                    Bounds mask=localBounds(shadow,(rad+penumbra+(FloeCast::enabled()?iceHalf:0))/std::abs(inclination));
                    if(std::copysign(1.,slope)*elevation<-radius-(FloeCast::enabled()?iceHalf:0)||std::abs(slope)<.08)mask.y1=0;
                    auto off=[&](const Bounds& b){return b.x1<0||b.x0>=c.w||b.y0>=c.h||b.y1<=0;};
                    if(off(b)&&off(mask))continue;
                    double rot=random()*twoPi+(random()-.5)*model.time*(.029+.403/(1+std::sqrt(stride*1.e4)));
                    double roll=random()*twoPi;
                    D pos=model.origin+relative;
                    float shade=random(),tilt=random()*.56f-.28f,stretch=random()*.28f+.537f;
                    rocks[count++]={b,mask,relative.f(),rad,float(std::cos(rot)),float(std::sin(rot)),tilt,stretch,
                        shade,float(std::cos(roll)),float(std::sin(roll)),0,alpha,penumbra};
                    if(zoomed)rocks[count-1].dim=float(.19/aim.zoom);
                    if(Cleavage::enabled())rocks[count-1].bed.prepare(rocks[count-1],false,model.time,a);
                    illuminate(rocks[count-1],pos,elevation,2*rad,a);
                    if(count==capacity)return;
                }
            }
            }
        }
    }
#else
    ;
#endif
    // A compact row index bounds the work of a strip independently of
    // image height. Fall back to the full list if many large fragments
    // fill the view at once. Preserve the original order in every row.
    int first[129],shift=0;
    bool indexed=false;
    uint16_t active[capacity*12];
    void indexRows(){
        indexed=false;
        shift=0;
        while(((camera.h-1)>>shift)>=128)shift++;
        int slots[128]{};
        auto interval=[&](int i){
            const auto& a=rocks[i].screen;
            const auto& b=rocks[i].umbra;
            int y0=std::min(a.y1>0?a.y0:camera.h,b.y1>0?b.y0:camera.h);
            int y1=std::max(a.y1,b.y1);
            y0=std::clamp(y0,0,camera.h);y1=std::clamp(y1,y0,camera.h);
            return std::pair<int,int>{y0>>shift, y1>y0?((y1-1)>>shift)+1:y0>>shift};
        };
        for(int i=0;i<count;++i){
            auto [a,b]=interval(i);
            for(int j=a;j<b;++j)++slots[j];
        }
        first[0]=0;
        for(int j=0;j<128;++j){first[j+1]=first[j]+slots[j];slots[j]=first[j];}
        if(first[128]>capacity*12)return;
        for(int i=0;i<count;++i){
            auto [a,b]=interval(i);
            for(int j=a;j<b;++j)active[slots[j]++]=uint16_t(i);
        }
        indexed=true;
    }
    void row(int y,int width){select(y,width,n,list);}
    void select(int y,int width,int* n,uint16_t (*list)[capacity])const{
        std::fill_n(n,(width+15)>>4,0);
        const int bucket=y>>shift;
        const int end=indexed?first[bucket+1]:count;
        for(int p=indexed?first[bucket]:0;p<end;++p){
            int i=indexed?active[p]:p;
            const Floe& rock=rocks[i];
            const Bounds& a=rock.screen;
            const Bounds& b=rock.umbra;
            auto cover=[&](const Bounds& box,int omit0,int omit1){
                if(!box.row(y))return;
                int x0=std::max(0,box.x0)>>4,x1=(std::min(width,box.x1)-1)>>4;
                for(int k=x0;k<=x1;++k)
                    if(k<omit0||k>omit1)list[k][n[k]++]=uint16_t(i);
            };
            cover(a,1,0);
            cover(b,a.row(y)?(a.x0>>4):1,a.row(y)?((a.x1-1)>>4):0);
        }
    }
    static Belt* forCamera(const Camera& c,const ringsim::Ring& model,float density){
        if(!density || c.w>8192)return nullptr;
        // A task can cover only a few rows. Keep independent geometry
        // for interleaved views, while sharing one set of row bins on
        // each CPU thread. Changing any camera or time bit invalidates
        // the cached projection. Player lists do not affect the belt.
        constexpr int views=8;
        struct Cache {
            Rows scratch;
            uint64_t stamp=0,age[views]{};
            std::unique_ptr<Belt> belt[views];
        };
        thread_local std::unique_ptr<Cache> state;
        if(!state)state.reset(new Cache);
        auto& store=*state;
        uint64_t now=++store.stamp;
        int oldest=0;
        for(int i=0;i<views;++i){
            if(!store.belt[i]){oldest=i;break;}
            const Camera& a=store.belt[i]->camera;
            if(std::memcmp(&a,&c,offsetof(Camera,count))==0 && a.nearBody==c.nearBody &&
               a.preciseTime()==c.preciseTime()&&
               (!ephemeris::enabled()||ephemeris::solarFrame(a).date(a.preciseTime())==
                                        ephemeris::solarFrame(c).date(c.preciseTime()))&&
               (a.nearBody!=1||std::memcmp(a.nearEye,c.nearEye,sizeof(a.nearEye))==0)){
                store.age[i]=now;
                return store.belt[i].get();
            }
            if(store.age[i]<store.age[oldest])oldest=i;
        }
        auto& worker=store.belt[oldest];
        if(!worker){
            worker.reset(new Belt);
            worker->n=store.scratch.n;
            worker->list=store.scratch.list;
        }
        store.age[oldest]=now;
        worker->reset(c,model,density);
        worker->indexRows();
        return worker.get();
    }
};
inline F floeUmbra(const Floe& rock,V point,F width){
    V offset=V(rock.center)-point;
    F ray=dot(offset,key());
    F radius=rock.radius*.692f;
    F separation=len(offset-key()*ray);
    F soft=hi(.041f*radius,rock.softness+.74f*width);
    F disk=ease(sat(.5f+(radius-separation)*(.5f/soft)));
    return 1-.927f*rock.alpha*disk*sat(.5f+ray/(2*radius));
}

// Irregular fragments have a flattened snow mantle, a secondary lobe,
// four fracture planes and occasional scooped surfaces. Their distance
// field never consults a screen-space noise source.
struct Fragment {
    const Floe& rock;
    V stretch,lobe;
    V capA,capB,capC,capD,pit;
    float width,grain,basin,lobeRadius,xShift,yShift,yLimit,yStep,cLimit,cStep,dLimit,dStep;
    bool hollow;
    F microGeometry;
    Fragment(const Floe& f,F cone):rock(f),
        stretch(.983f+.30f*f.tilt,1.03f+1.45f*(.823f-f.stretch),1.187f+.366f*f.tilt),
        lobe(.354f+.311f*f.tilt,.43f*f.tilt,-.24f+.27f*f.shade),
        width(f.stretch-.083f),grain(.0712f+.0752f*f.shade),basin(.077f+.982f*(f.shade-.71f)),
        microGeometry(.29f*smooth(.038f,.007f,cone)){
        const auto& fracture=f.bed;
        if(fracture.width>0){
            capA=V(fracture.principal);capB=V(fracture.slip);
            capC=V(fracture.left);capD=V(fracture.right);
            lobe=V(fracture.knob);lobeRadius=fracture.knobSize;
            hollow=fracture.scarSize>0;pit=V(fracture.scar);basin=fracture.scarSize;
            width=fracture.width;xShift=fracture.shift;yShift=fracture.offset;
            stretch=V(fracture.metric);
            yLimit=fracture.slope;cLimit=fracture.edge;dLimit=fracture.heel;
            yStep=cStep=dStep=0;
        }else{
            capA=V(.336f,.893f,.298f);capB=V(.712f,-.322f,.613f);
            capC=V(-.63f,.221f,.738f);capD=V(-.728f,-.633f,.262f);
            pit=V(.322f,.14f,.417f+.32f*f.tilt);hollow=f.shade>.714f;
            lobeRadius=.274f+.165f*f.shade;
            xShift=.382f*f.tilt;yShift=.441f*f.tilt;
            yLimit=.674f;yStep=.186f*f.tilt;
            cLimit=.463f;cStep=.34f*f.shade;
            dLimit=.733f;dStep=.172f*f.shade;
        }
    }
    // Carry the derivative at the first contact only. Marching and
    // shadow samples evaluate the same unaltered field without it.
    template<bool slope=false>
    inline F shape(V p,V* normal=nullptr)const{
        V frame=p*stretch,satellite=p-lobe;
        F mainLength=len(frame),lobeLength=len(satellite);
        F round=(mainLength-.821f)*.797f;
        F other=lobeLength-lobeRadius;
        F f=lo(round,other);
        V derivative(0);
        if constexpr(slope){
            derivative=sel(other<round,satellite*(1/hi(1.e-6f,lobeLength)),
                           frame*stretch*(.797f/hi(1.e-6f,mainLength)));
        }
        auto cut=[&](F value,V n){
            if constexpr(slope)derivative=sel(value>f,n,derivative);
            f=hi(f,value);
        };
        F x=dot(p,capA)+xShift,y=dot(p,capB)-yShift;
        cut(absF(x)-width,capA*signCopy(1,x));
        cut(absF(y)-yLimit-yStep,capB*signCopy(1,y));
        cut(dot(p,capC)-cLimit-cStep,capC);
        cut(dot(p,capD)-dLimit+dStep,capD);
        if(hollow){
            V offset=p-pit;
            F r=len(offset);
            cut(basin-r,-offset*(1/hi(1.e-6f,r)));
        }
        V g=p*3.16f+V(16.1f*rock.shade,51.7f*rock.tilt,18.3f*rock.stretch);
        F relief=0;
        if constexpr(slope){
            auto low=particulate::grain(g);
            relief=low.value;
            V ridge=low.slope;
            if(any(microGeometry>0)){
                auto high=particulate::grain(g*2.81f);
                relief=relief+high.value*microGeometry;
                ridge=ridge+high.slope*(2.81f*microGeometry);
            }
            derivative=derivative+ridge*(3.16f*grain);
        }else{
            relief=noise(g);
            if(any(microGeometry>0))relief=relief+noise(g*2.81f)*microGeometry;
        }
        f=f+grain*relief;
        F r=len(p);
        cut(r-.972f,p*(1/hi(1.e-6f,r)));
        if constexpr(slope)*normal=norm(derivative+V(1.e-6f));
        return f;
    }
};
// Start from the analytic sphere interval. Sample the bounded asymmetric
// field inside it, solve the first negative interval and interpolate the
// local minimum for partial silhouette coverage.
IN_GIANT void floe(const Floe& rock,V ray,F pixel,ringsim::Particles& visibleLayers)
#ifdef PART_GIANT
{
    F depth=visibleLayers.limit();
    V p=-V(rock.center)*(1.f/rock.radius);
    F t=-dot(p,ray); V q=p+ray*t;
    F d2=dot(q,q);
    F cone=lo(1.69f,hi(.00001f,pixel*t));
    F shell=ease(sat(.5f+(1-d2-sq(cone)*.082f)*(.336f/cone)));
    auto possible=(t>0)&(shell>0)&(t*rock.radius<depth+rock.radius);
    if(!any(possible))return;
    auto rotate=[&](V v){
        if(rock.bed.width>0)
            return V(dot(v,V(rock.bed.frameX)),dot(v,V(rock.bed.frameY)),dot(v,V(rock.bed.frameZ)));
        F x=v.x*rock.c+v.z*rock.s;
        return V(x*rock.tx+v.y*rock.ty,v.y*rock.tx-x*rock.ty,v.z*rock.c-v.x*rock.s);
    };
    V a=rotate(q),w=rotate(ray);
    Fragment field(rock,cone);
    V u=a*field.stretch,v=w*field.stretch;
    F inv=1/dot(v,v),center=-dot(u,v)*inv;
    V b=u+v*center;
    F detail=smooth(.239f,.018f,cone);
    // Between the resolved fragment and a speck, retain its main
    // cleavage. Restore part of the mantle area the old ellipse had
    // already averaged away, then clip against the actual split.
    F proxy=smooth(.85f,.28f,cone)*(1-sq(detail));
    F chord=.569f+.055f*proxy-dot(b,b);
    F half=sqrtF(hi(0,chord*inv)),entry=center-half;
    F edge=.413f*chord,facet=0,invPixel=1/cone;
    if(any(possible&(proxy>0))){
        // Project the existing chord onto the slab. The interval
        // overlaps it iff abs(mid) <= width + span. Its front end
        // sets the visible face fraction over the detector width.
        F rate=dot(w,field.capA),mid=dot(a,field.capA)+field.xShift+rate*center;
        F span=absF(rate)*half;
        F gap=field.width+span-absF(mid);
        edge=edge-proxy*hi(0,edge-.60f*gap);
        F cut=span-signCopy(1,rate)*mid-field.width;
        F face=sat(.5f+cut*invPixel)*sat(3*absF(rate));
        facet=signCopy(.84f*proxy*face,-rate);
    }
    F cover=lo(shell,ease(sat(.5f+edge*invPixel)));
    if(any(possible&(detail>0))){
        F extent=sqrtF(hi(1-d2,.31f*cone));
        // A ray must enter the union of the stretched primary and
        // its compacted lobe. Include both noise fields and the entire
        // detector shoulder. Never reject a visible coarse blend.
        const F pad=field.grain*(1+field.microGeometry)+1.21f*cone+.001f;
        const V relative=a-field.lobe;
        const F l2=dot(relative,relative)-sq(dot(relative,w));
        auto coarse=(detail<1)&(cover>0);
        auto reaches=possible&((dot(b,b)<sq(.821f+pad*(1/.797f)))|(l2<sq(field.lobeRadius+pad)));
        F margin=extent*1.09f;
        auto slab=[&](V n,F bias,F size){
            return absF(dot(a,n)+bias)<size+pad+absF(dot(w,n))*margin;
        };
        reaches=reaches&slab(field.capA,field.xShift,field.width)
                       &slab(field.capB,-field.yShift,field.yLimit+field.yStep);
        if(!any((possible&coarse)|reaches))return;
        F step=extent*(1.f/6);
        F low=-extent,high=extent,fl=100,fh=100;
        F previous=field.shape(a-w*extent);
        F best=previous,nearest=-extent;
        F before=previous,after=previous;
        #pragma GCC unroll 1
        for(int i=1;i<=12;i++){
            F z=-extent+i*step;
            F current=field.shape(a+w*z);
            auto first=(current<0)&(fh>0);
            low=sel(first,z-step,low);high=sel(first,z,high);
            fl=sel(first,previous,fl);fh=sel(first,current,fh);
            auto closer=current<best;
            after=sel(nearest>z-1.5f*step,current,after);
            before=sel(closer,previous,before);
            nearest=sel(closer,z,nearest);
            best=lo(current,best);
            previous=current;
            // The first entrance and unit silhouette coverage are fixed
            // once every visible lane is deeper than one pixel radius.
            if(!any((possible&(detail>0))&(best>-1.21f*cone)))break;
        }
        F shift=lo(.5f,hi(-.5f,.5f*(before-after)/hi(.00001f,before+after-2*best)));
        F refined=nearest+shift*step;
        if(any((possible&(detail>0))&(best>-1.21f*cone)))
            best=lo(best,field.shape(a+w*refined));
        F shapeCoverage=lo(shell,ease(sat(.5f-best*(.416f/cone))));
        cover=mix(cover,shapeCoverage,detail);
        if(!any(possible&(cover>.00001f)))return;
        // A grazing ray with no sign change uses the resolved
        // silhouette minimum. There is no root to refine.
        auto found=fh<0;
        if(any(possible&found&(detail>0))){
            #pragma GCC unroll 2
            for(int i=0;i<2;++i){
                F mid=mix(low,high,sat(fl/hi(.000001f,fl-fh)));
                F value=field.shape(a+w*mid);
                auto outside=value>0;
                low=sel(outside,mid,low);fl=sel(outside,value,fl);
                high=sel(outside,high,mid);fh=sel(outside,fh,value);
            }
            F contact=mix(low,high,sat(fl/hi(.000001f,fl-fh)));
            entry=mix(entry,sel(found,contact,refined),detail);
        }else entry=mix(entry,refined,detail);
    }
    F dist=(t+entry)*rock.radius;
    auto hit=possible&(cover>.00001f)&(dist<depth)&(dist>0);
    if(!any(hit))return;
    V pos=a+w*entry,gradient=pos*field.stretch*field.stretch;
    V n=norm(gradient*(1-absF(facet))+field.capA*(.82f*facet)+V(1.e-6f));
    V normal=n;
    V light=rotate(key()),second=rotate(sunlight());
    F shadow=1,occlusion=1,fine=0,rough=0,seam=0,strata=0;
    if(any(hit&(detail>0))){
        F footprint=cone*(1+.742f*sq(1-sat(-dot(w,n))));
        V original=n,g;
        field.shape<true>(pos,&g);
        normal=sel(detail>0,g,n);
        F antialias=smooth(.092f,.0048f,footprint);
        n=norm(mix(n,g,detail*(.671f+.329f*antialias)));
        shadow=mix(1,sat(.41f+field.shape(pos+light*.169f)*6.13f),detail);
        occlusion=mix(1,.53f+.47f*sat(field.shape(pos+n*.121f)*10.1f),detail);
        auto crust=particulate::fracture(pos*3.91f,n,footprint*3.91f,rock.shade);
        rough=crust.facet;fine=crust.grit;
        occlusion=occlusion*(1-.393f*crust.cavity);
        n=crust.n;
        strata=noise(pos*8.46f+V(rock.tilt*13.72f))*smooth(.143f,.019f,footprint);
        const bool broken=rock.bed.width>0;
        const V axis=broken?field.capA:V(.312f,.887f,-.351f);
        const V shift=broken?axis*.61f:V(.192f,.569f,-.22f);
        F split=dot(pos,axis)+.146f*strata+.019f*rough+(broken?rock.bed.vein:rock.tilt);
        seam=bell(split/(.021f+.667f*footprint))*smooth(.089f,.021f,footprint);
        n=sel(detail>0,norm(n+shift*(seam*split/hi(.017f+footprint,absF(split)))),original);
    }
    F incidence=sat(dot(n,light));
    F rim=sat(dot(n,second));
    F eye=sat(-dot(n,w));
    F scatter=.12f+.55f*rock.shade+.33f*rock.ice;
    F fresnel=.019f+.182f*pow4(1-eye);
    F frost=sat(.767f+.227f*rough+.197f*fine-.725f*rock.tilt+.267f*strata-.27f*seam);
    // At opposition the incidence-weighted disc mean of cos^16
    // is 3/19. Unresolved facets return that diffuse component.
    F spec=3.f/19.f;
    if(any(hit&(detail>0))){
        F peak=pow16(sat(dot(n,norm(light-w+V(1.e-6f)))));
        spec=mix(spec,peak,detail*(.12f+.40f*rock.ice*frost));
    }
    V mantle=mix(V(.145f,.107f,.083f),V(.934f,.971f,1.017f),frost*scatter);
    F sun=rock.direct,amber=rock.fill;
    V ambient=V(.004f,.007f,.013f)+V(.84f,.57f,.34f)*(rock.glow*(.59f+.41f*dot(n,rotate(ringAxis()))));
    const auto& lamp=rock.lamp;
    if(lamp.active&&any(hit&(detail>0))){
        const V axis=rotate(ringAxis());
        const F elevation=lamp.height+rock.radius*dot(pos,axis);
        // Project the detector along the tangent plane at first contact.
        // Include the change in depth along a tilted facet. Limit the
        // linear approximation near the silhouette to the local rock.
        const F cosine=dot(normal,w);
        const F inv=signCopy(1/hi(.08f,absF(cosine)),cosine);
        const F width=len(axis-normal*(dot(w,axis)*inv))*pixel*dist;
        const F span=.5f*lo(.72f*rock.radius,width);
        const V radial=-V(lamp.center);
        const V offset=(q+ray*entry)*rock.radius;
        sun=mix(sun,lamp.primary.received(elevation,span,offset,radial,key(),lamp.radial),detail);
        amber=mix(amber,lamp.companion.received(elevation,span,offset,radial,sunlight(),lamp.radial),detail);
        const F facing=sat(.5f+.5f*dot(n,axis));
        const F ascent=ease(sat(.5f+.5f*elevation/sqrtF(sq(ringsim::iceHalf)+sq(span))));
        const F d=dot(n,rotate(V(lamp.center)));
        const F radius=lamp.radius;
        const F receive=sel(d>radius,d,sq(hi(0,d+radius))/(4*radius));
        const V planet=V(.004f,.007f,.013f)+V(.893f,.593f,.356f)*(lamp.planet*receive);
        ambient=mix(ambient,planet,detail);
        const F reflected=lamp.primary.returned(ascent,facing);
        const F secondary=lamp.companion.returned(ascent,facing);
        const V mineral=mix(V(.461f,.279f,.177f),V(1.001f,1.016f,1.052f),F(rock.ice));
        ambient=ambient+mineral*detail*(V(1,.968f,.943f)*reflected+V(1,.66f,.38f)*secondary);
    }
    F visible=shadow*sun;
    F opposition=.56f+.44f*sat(.5f-.5f*dot(w,light));
    F wrap=sat(.752f*incidence+.226f*opposition*incidence/hi(.29f,eye+incidence));
    V radiance=mantle*(ambient+V(1,.955f,.892f)*(wrap*visible)+V(1,.66f,.38f)*(rim*amber));
    radiance=radiance+V(.752f,.829f,.934f)*((fresnel*.147f+.176f*spec)*visible*incidence);
    radiance=radiance+V(.042f,.077f,.094f)*(sq(1-eye)*sat(.19f+dot(w,light))*frost*visible);
    radiance=radiance*(occlusion*hi(.19f,1+.252f*rough+.167f*fine-.393f*seam+.156f*strata));
    radiance=V(sqrtF(radiance.x),sqrtF(radiance.y),sqrtF(radiance.z));
    F haze=sat(dist*rock.dim);
    F coverage=mask(cover*rock.alpha,hit);
    visibleLayers.insert(dist,coverage,mix(radiance,V(.572f,.512f,.461f),haze*.52f));
}
#else
;
#endif
}
