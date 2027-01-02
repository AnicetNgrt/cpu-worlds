#pragma once
#include "parts.hpp"
#include "terrain.hpp"
#include "airlight.hpp"
// Common lighting sample for a forward-shaded object. Values are linear,
// in units of irradiance normal to the unobstructed primary star. The
// direct terms exclude the surface cosine, local shadows and the BRDF.
namespace peri::radiometry {
struct Sample {
    V key,secondary,diffuse,specular;
};
inline V positiveLight(V a){return V(hi(0,a.x),hi(0,a.y),hi(0,a.z));}
struct Context {
    int body=-1;
    // All apparent solid angles live in the same rotating chart as
    // the primary eye. A texture containing baked neighbouring disks
    // cannot preserve their limb, occlusion or proper motion on glass.
    struct Disk {
        int id=-1;
        V center,aim,x,y,z,white,red;
        float radius=0,threshold=0,flux=1,second=1;
        V local(V n)const{return {dot(n,x),dot(n,y),dot(n,z)};}
    };
    Disk discs[5];
    int count=0;
    float surfaceRadius=0;
    static bool resolved(){
        static const bool v=[](){
            const char* p="1";
            return !p||*p!='0';
        }();
        return v;
    }
    void locate(const Camera& c){
        using E=::ephemeris::Vector;
        int from=::ephemeris::domain(body>=0?body : ::ephemeris::body());
        double t=c.preciseTime();
        auto origin=::ephemeris::position(from,t);
        auto point=[](Vec p){return E{p.x,p.y,p.z};};
        auto vector=[](E p){return V(float(p.x),float(p.y),float(p.z));};
        const E anchor=point(from==5?meridian.pos:world[from].pos);
        const E base=body>=0?point(world[body].pos):E{};
        const E here=base+E{eye.x.v[0],eye.y.v[0],eye.z.v[0]};
        surfaceRadius=body>=0?world[body].radius+radiometry::base(body):0;
        count=0;
        for(int i=0;i<5;i++){
            if(i==body)continue;
            int destination=::ephemeris::domain(i);
            bool remote=from!=destination&&::ephemeris::travelling();
            auto where=remote?::ephemeris::position(destination,t):origin;
            E p=point(world[i].pos);
            if(remote){
                E delta=(where.center-origin.center)*1.e-6+where.local.forward(p-point(world[destination].pos));
                p=anchor+origin.local.inverse(delta);
            }
            E dir=p-here;
            double radius=world[i].radius+radiometry::base(i);
            if(dir.length()<radius||radius<dir.length()*2.e-6)continue;
            auto& target=discs[count++];
            target.id=i;
            target.radius=float(radius);
            target.center=vector(p-base);
            target.aim=vector(dir.unit());
            target.threshold=float(std::cos(std::asin(std::min(1.,radius/dir.length()))+
                                      std::asin(std::min(1.,.092/dir.length()))+.032));
            target.x=vector(origin.local.inverse(where.local.x));
            target.y=vector(origin.local.inverse(where.local.y));
            target.z=vector(origin.local.inverse(where.local.z));
            auto sun=::ephemeris::at(i,t);
            target.white=vector(sun.key);
            target.red=vector(sun.amber);
            target.flux=float(sun.mainFlux);
            target.second=float(sun.amberFlux);
        }
    }
    inline V disks(V pos,V ray,F rough)const{
        V output(0);
        F sky=1.f;
        if(surfaceRadius>0){
            F d=sqrtF(hi(1.e-14f,dot(pos,pos)));
            F cutoff=-sqrtF(hi(0.f,1.f-sq(sat(surfaceRadius/d))));
            sky=smooth(-.00058f,.00058f,dot(pos,ray)/d-cutoff);
            if(!any(sky>0))return output;
        }
        // Estimate projected GGX support in direction-vector chord
        // units. At the optical axis a rough sheet averages the disk
        // over its solid angle. A polished window retains a sharp limb.
        F spread=.00053f+sq(rough)*.342f;
        for(int i=0;i<count;i++){
            const Disk& q=discs[i];
            if(!any(dot(ray,q.aim)>q.threshold-spread))continue;
            V r=q.center-pos;
            F d=sqrtF(hi(1.e-8f,dot(r,r)));
            V center=r*(1/d);
            F radius=sat(q.radius/d);
            F mu=dot(center,ray);
            F chord=sqrtF(hi(0.f,2.f-2.f*mu));
            F edge=radius*sqrtF(2.f/(1.f+sqrtF(hi(0.f,1.f-sq(radius)))));
            F fraction=disk((edge-chord)/spread)*sq(edge)/(sq(edge)+sq(spread)*1.3f);
            F power=fraction*sky;
            if(!any(power>0.f))continue;
            F depth=mu-sqrtF(hi(0.f,sq(mu)+sq(radius)-1.f));
            V point=ray*depth-center;
            V n=q.local(point*(1.f/sqrtF(hi(1.e-14f,dot(point,point)))));
            V light=V(1,.944f,.843f)*(q.flux*sat(dot(n,q.white)))+
                    V(1.33f,.863f,.527f)*(.112f*q.second*sat(dot(n,q.red)));
            output=output+paint(q.id,n)*light*power;
        }
        return output;
    }
    pelagic::Eclipse eclipse;
    double seconds=0;
    V eye=V(0);
    V floorColor=V(.124f,.162f,.174f);
    std::shared_ptr<const geo::skylight::Dome> environment;
    IN_GLAZE void prepare(const Camera& c,int id)
#ifdef PART_GLAZE
    {
        body=id>=0&&id<5?id:-1;
        environment.reset();
        eye=V(c.pos);
        seconds=c.preciseTime();
        if(body<0){if(resolved())locate(c);return;}
        eye=c.nearBody==body?V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])):eye-V(world[body].pos);
        if(resolved())locate(c);
        if(body==2){floorColor=V(.126f,.113f,.102f);return;}
        if(body==1){floorColor=V(.58f,.377f,.24f);return;}
        floorColor=body==4?V(.639f,.728f,.772f):body==3?V(.155f,.091f,.059f):V(.122f,.168f,.114f);
        const float altitude=len(eye).v[0]-world[body].radius;
        if(body==0&&atmosphere::fields[0].valid()){
            eclipse.prepare(eye,peri::key(),altitude,10.f,seconds,atmosphere::fields[0].preciseFraction(seconds),&c);
        }
        if(altitude>.156f)return;
        geo::Frame f;
        f.camera(body,c);
        environment=geo::skylight::Dome::forGround(f,seconds);
        if(body==0){
            float ground=f.level+f.raw;
            F water=smooth(7830.f,7690.f,F(ground));
            F cover=smooth(10420.f,14800.f,F(ground)+std::abs(f.up.y)*1670.f);
            V land=mix(V(.091f,.142f,.072f),V(.612f,.689f,.761f),cover);
            floorColor=mix(land,V(.022f,.049f,.073f),water);
        }
    }
#else
    ;
#endif
    inline V fromEye(V relativeMetres)const{return eye+relativeMetres*1.e-6f;}
    static inline V mean(int id){
        if(id==0)return V(.208f,.317f,.443f);
        if(id==1)return V(.623f,.462f,.289f);
        if(id==2)return V(.148f,.126f,.106f);
        if(id==3)return V(.237f,.103f,.061f);
        return V(.53f,.662f,.725f);
    }
    inline met::Gas giant(V n,F h)const{
        const auto& state=atmosphere::fields[1];
        V center(-.512852086f,.260681562f,-.817941233f);
        V u=norm(cross(ringAxis(),center)),v=cross(center,u);
        return met::giant<false>(state,state.preciseFraction(seconds),n,h,u,v,center);
    }
    inline V paint(int id,V n)const{
        if(id==1&&atmosphere::fields[1].valid()){
            auto cell=giant(n,.12f);
            V base=mix(V(.413f,.117f,.051f),V(.862f,.749f,.523f),cell.tint);
            return mix(base,V(.902f,.827f,.714f),sat(1-cell.light)*.19f);
        }
        if(id==0&&nimbus::water()){
            auto layer=nimbus::Stack(seconds).query(nimbus::uv(n),.00808f);
            F air=sat(1.f-nimbus::Stack::direct(layer.overhead,F(.518f)));
            F pole=smooth(.74f,.949f,absF(n.y));
            V bed=mix(V(.043f,.132f,.26f),V(.689f,.812f,.906f),pole);
            return mix(bed,V(.932f,.959f,.996f),air);
        }
        return mean(id);
    }
    inline void neighbours(Sample& s,V absolute,V normal,V reflected,F rough,bool aperture=true)const{
        if(resolved()){
            V p=body<0?absolute:absolute-V(world[body].pos);
            for(int j=0;j<count;++j){
                const auto& q=discs[j];V center=q.center-p;
                auto pass=[&](V axis,float angle){
                    if(Transit::enabled())
                        return occultation(q.id,center,axis,q.radius,angle<.004f);
                    F range=dot(axis,center);
                    F d=len(center-axis*range)-q.radius;
                    F f=sel(range>0,disk(d/hi(.00001f,range*angle)),F(1));
                    return V(f,f,f);
                };
                s.key=s.key*pass(peri::key(),.0055f);
                s.secondary=s.secondary*pass(sunlight(),.0029f);
                F d=hi(.0001f,len(center));
                V aim=center*(1/d);
                F ratio=sat(q.radius/d);
                F mu=hi(-1,lo(1,dot(q.local(-aim),q.white)));
                F phase=sq(.5f+.5f*mu)*(.93f-.226f*mu);
                F facing=sat(dot(aim,normal)+.227f*ratio);
                s.diffuse=s.diffuse+mean(q.id)*(phase*sq(ratio)*facing);
            }
            if(aperture)s.specular=s.specular+disks(p,reflected,rough);
            return;
        }
        for(int i=0;i<5;i++){
            if(i==body)continue;
            V centre=V(world[i].pos)-absolute;
            float radius=world[i].radius+base(i);
            F d=sqrtF(hi(1.e-8f,dot(centre,centre)));
            V aim=centre*(1/d);
            auto visibility=[&](V direction,float aperture){
                if(Transit::enabled())
                    return occultation(i,centre,direction,radius,aperture<.004f);
                F axial=dot(direction,centre);
                V offset=centre-direction*axial;
                F visibility=disk((len(offset)-radius)/hi(.00001f,axial*aperture));
                F f=sel(axial>0,visibility,F(1));
                return V(f,f,f);
            };
            s.key=s.key*visibility(peri::key(),.0055f);
            s.secondary=s.secondary*visibility(sunlight(),.0029f);
            // A diffuse sphere illuminates a nearby hull over its actual
            // solid angle. Use the illuminated fraction for the broad
            // diffuse term; resolve the local normal in the mirror ray.
            F ratio=sat(radius/d);
            F mu=hi(-1,lo(1,dot(-aim,peri::key())));
            F phase=sq(.5f+.5f*mu)*(.93f-.226f*mu);
            F facing=sat(dot(aim,normal)+.227f*ratio);
            s.diffuse=s.diffuse+mean(i)*(phase*sq(ratio)*facing);
            F on=dot(reflected,aim);
            F cosRadius=sqrtF(1-sq(ratio));
            F spread=.00023f+sq(rough)*(.092f+.19f*ratio);
            F weight=ease(sat(.5f+.5f*(on-cosRadius)/spread));
            if(!any(weight>0))continue;
            F power=sq(ratio)/(sq(ratio)+sq(spread)*1.3f);
            F distance=on-sqrtF(sq(on)-sq(cosRadius));
            V point=reflected*distance-aim;
            V n=point*(1.f/sqrtF(hi(1.e-9f,dot(point,point))));
            V light=primary()*sat(dot(n,peri::key()))+amber()*sat(dot(n,sunlight()));
            s.specular=s.specular+paint(i,n)*light*(power*weight);
        }
    }
    IN_GLAZE Sample radiance(V pos,V normal,V reflected,F roughness,bool aperture=true,bool surveyed=false)const
#ifdef PART_GLAZE
    {
        Sample s{primary(),amber(),V(.00021f,.00032f,.00057f),V(.00019f,.00034f,.00067f)};
        V absolute=body<0?pos:V(world[body].pos)+pos;
        if(body>=0){
            F distance=sqrtF(hi(.00001f,dot(pos,pos)));
            V n=pos*(1/distance);
            F altitude=distance-world[body].radius;
            F h=hi(0,altitude-base(body));
            F face=dot(n,normal),view=dot(n,reflected);
            F mu=dot(n,peri::key()),sun=dot(n,sunlight());
            F skyward=sat(.5f+.5f*face);
            V direct=beam(body,n,h,mu,.0055f,seconds);
            V rim=beam(body,n,h,sun,.0029f,seconds);
            s.key=primary()*direct;
            s.secondary=amber()*rim;
            V upward(0),downward(0),lobe(0);
            if(body==0||body>=3){
                Coefficients coefficients(body);
                // A hull can be above a cloud whose shadow still covers
                // the water or ground below. Attenuate each direct source
                // at the receiving boundary before solving its diffuse
                // return, independently of the direct beam at the hull.
                const bool resolvedSky=body==0&&nearsky::there();
                V floorKey=beam(body,n,F(0),mu,.0055f,seconds);
                V floorRim=beam(body,n,F(0),sun,.0029f,seconds);
                if(resolvedSky){
                    floorKey=floorKey*visibility<0>(n,F(base(0)),peri::key(),seconds,&eclipse);
                    floorRim=floorRim*visibility<0>(n,F(base(0)),sunlight(),seconds,nullptr);
                }
                auto field=coefficients.read(h,mu,floorColor,floorKey);
                auto companion=coefficients.read(h,sun,floorColor,floorRim);
                upward=field.sky*primary()+companion.sky*amber();
                downward=field.ground*primary()+companion.ground*amber();
                // Correlation of the angular intensity with the tangent
                // towards the star is the first nonvertical moment.
                V tangent=peri::key()-n*mu;
                V axis=tangent*(1/sqrtF(hi(.0001f,dot(tangent,tangent))));
                V horizontal=field.tangent*primary();
                V diffuse=positiveLight(mix(downward,upward,skyward)+horizontal*(2*dot(normal,axis)));
                V meanAbove=field.mean*primary()+companion.mean*amber();
                V env=positiveLight(meanAbove+(upward-downward)*(.75f*view)+horizontal*(3*dot(reflected,axis)));
                F cover=1;
                if(body==0){
                    cover=visibility<0>(n,altitude,peri::key(),seconds,&eclipse);
                    s.secondary=s.secondary*visibility<0>(n,altitude,sunlight(),seconds,nullptr);
                }
                if(body==4)cover=visibility<4>(n,altitude,peri::key(),seconds,nullptr);
                if(environment){
                    const auto& map=*environment;
                    F local=smooth(.049f,.003f,absF(altitude-.00805f));
                    V sky=map.ambient(normal);
                    V mirror=map.specular(reflected,roughness);
                    if(body==0){
                        if(map.arc)mirror=map.arc->specular(mirror,reflected,roughness,altitude*1.e6f);
                    }
                    // Nearest sky radiance comes from the same three
                    // weather integrals used by terrain. Keep the lower
                    // hemisphere supplied by the actual ground response.
                    V floor=resolvedSky?downward:downward*(.42f+.58f*cover);
                    // The surveyed site receives the same dome as the
                    // neighboring terrain. Its ambient coefficients already
                    // integrate the clamped cosine. Fresnel reflection and
                    // wall visibility are applied at the actual receiver.
                    V close=(surveyed?sky:sky*.84f)+floor*(1-skyward);
                    F cross=ease(sat(.5f+.5f*view/(.004f+.29f*roughness)));
                    diffuse=mix(diffuse,close,local);
                    env=mix(env,mix(floor,surveyed?mirror:mirror*.56f,cross),local);
                }
                s.key=s.key*cover;
                s.diffuse=s.diffuse+diffuse;
                s.specular=s.specular+mix(env,diffuse,pow4(roughness));
                if(body==4&&polarLight::active()){
                    V ice=polarLight::down(n,normal,reflected,altitude,roughness,seconds);
                    s.diffuse=s.diffuse+ice*.55f;
                    s.specular=s.specular+ice;
                }
            }else{
                V color=floorColor;
                F directSky=1;
                if(body==1&&atmosphere::fields[1].valid()){
                    auto cell=giant(n,altitude);
                    directSky=mix(1,cell.light,smooth(.215f,.168f,altitude));
                    upward=V(.773f,.663f,.514f)*((1-directSky)*(.164f+.217f*sat(mu)));
                    color=mix(V(.401f,.168f,.091f),V(.827f,.686f,.486f),cell.tint);
                    s.key=s.key*directSky;
                }
                V light=(s.key*sat(mu)+s.secondary*sat(sun)+upward);
                F scale=world[body].radius/distance;
                F horizon=-sqrtF(1-sq(sat(scale)));
                F spread=.0014f+.204f*roughness;
                F base=ease(sat(.5f+.5f*(horizon-view)/spread));
                V ground=color*light;
                s.diffuse=s.diffuse+mix(ground*sq(scale),upward,skyward);
                s.specular=s.specular+mix(upward,ground,base);
            }
        }
        neighbours(s,absolute,normal,reflected,roughness,aperture);
        return s;
    }
#else
    ;
#endif
};
}
