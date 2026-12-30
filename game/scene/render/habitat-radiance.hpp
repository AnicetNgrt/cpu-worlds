#pragma once
#include "parts.hpp"
#include "habitat-shutter.hpp"
#include "habitat-craft.hpp"
#include "habitat-indirect.hpp"
#include "metal.hpp"
#include "irradiance.hpp"
#include "habitat-starlight.hpp"
#include "habitat-planet.hpp"
#include "ephemeris.hpp"
#include <cstdlib>
#include <cstring>

namespace peri::yard {
// Sample the angular field once per camera using static world axes.
// A rotating camera must never drag a reflected highlight with it.
struct Observatory {
    // Two absorbing soda-lime lites with an air gap. Keep the two
    // polarisation powers together after the first boundary, then sum
    // the incoherent internal round trips within and between lites.
    struct Laminate {
        F coverage=0,front=0,sharp=1,clear=1;
        V through=V(1),returned=V(0);
        static V normal(){return V(.11206251f,.12289504f,.12755407f);}
        void resolve(F mu,F fraction,F span=0){
            coverage=fraction;
            F g=sqrtF(1.52f*1.52f-1+sq(mu));
            F k=(1.52f*1.52f)*mu;
            front=.5f*(sq((g-mu)/(g+mu))+sq((g-k)/(g+k)));
            F path=1.52f/g-1;
            auto channel=[&](float tau,F& reflected){
                // Quadratic Beer expansion over the extra refracted
                // length. Even at grazing this is less than .33 lites.
                F x=path*((1-tau)*(.5f*(3-tau)));
                F tint=tau*(1-x+.5f*sq(x));
                F T=tint*sq(1-front)/(1-sq(tint*front));
                F R=front*(1+tint*T);
                F total=sq(T)/hi(.000001f,1-sq(R));
                reflected=R*(1+total);
                return total;
            };
            through.x=channel(.84f,returned.x);
            through.y=channel(.89f,returned.y);
            through.z=channel(.91f,returned.z);
            // R_pair = R_lite * (1 + T_pair). The outer lite
            // carries the focused image. The thermal backing sees
            // the wider incoming lobe through the laminate. Transfer
            // unresolved bays into the same shared angular integral.
            F resolved=smooth(.91f,.34f,span);
            clear=sel(fraction>0,resolved/(1.f+through.y),F(1));
            sharp=mix(F(1),clear,fraction);
        }
    };
    struct Opening {
        F coverage,escape,reach,finish;
        static unsigned options(){
            static const unsigned n=[](){
                const char* p=std::getenv("PERI_HABITAT_REVEAL");
                return p?unsigned(std::atoi(p))&63u:63u;
            }();
            return n;
        }
    };
    static bool pane(){
        static const bool result=[](){auto* c="1";return !c||*c!='0';}();
        return result;
    }
    static constexpr int side=48, pitch=side+2;
    static constexpr int count=pitch*pitch;
    static bool enabled(){
        static const bool result=[](){
            const char* p="1";
            return !p||*p=='1'&&!p[1];
        }();
        return result;
    }
    // Keep an incident-light frame on the settlement datum. Directions
    // transform through the surveyed local basis, positions are metres.
    struct Site {
        radiometry::Context air;
        V x,y,z;
        V global(V p)const{return {dot(p,x),dot(p,y),dot(p,z)};}
        V position(V q)const{return air.fromEye(global(q));}
        struct Incident { V key,secondary; };
        Incident receive(V here)const{
            V pos=position(here);
            F r=len(pos),alt=r-world[air.body].radius;
            V up=pos*(1.f/r);
            F height=hi(0,alt-radiometry::base(air.body));
            V white=peri::key(),red=peri::sunlight();
            V direct=radiometry::primary()*radiometry::beam(air.body,up,height,dot(up,white),float(::ephemeris::sun().mainAngle),air.seconds);
            V companion=radiometry::amber()*radiometry::beam(air.body,up,height,dot(up,red),float(::ephemeris::sun().amberAngle),air.seconds);
            if(air.body==0){
                direct=direct*radiometry::visibility<0>(up,alt,white,air.seconds,&air.eclipse);
                companion=companion*radiometry::visibility<0>(up,alt,red,air.seconds,nullptr);
            }else if(air.body==1&&atmosphere::fields[1].valid()){
                auto cell=air.giant(up,alt);
                direct=direct*mix(1,cell.light,smooth(.215f,.168f,alt));
            }else if(air.body==4)direct=direct*radiometry::visibility<4>(up,alt,white,air.seconds,nullptr);
            return {direct,companion};
        }
    };
    std::unique_ptr<Site> site;
    std::unique_ptr<radiometry::Context> deck;
    V main,rim;
    float primaryRadius,companionRadius;
    V linearX,linearY,linearZ,quadX,quadY,quadZ;
    V xy=V(0),xz=V(0),yz=V(0);
    bool resolved=false;
    alignas(64) float image[3][count];
    // The local horizon separates two very different incident fields.
    // Carry its jump separately from the smooth spherical harmonics.
    // This lets a rough lobe integrate sky and ground on opposite sides
    // of a crest without sampling the one direction at its centre.
    struct Horizon {
        Vec up{},jump{},mean{},x{},y{},z{},xx{},yy{},zz{},xy{},xz{},yz{};
        float cut=0;
        bool uniform=true,local=false;
        using Pt=colonies::Pt;
        void project(const float source[3][count],Pt axis,double edge,bool ground){
            local=ground;up=axis.f();cut=float(edge);
            Pt first{source[0][pitch+1],source[1][pitch+1],source[2][pitch+1]};
            Pt c{},a{},b{},d{},aa{},bb{},dd{},ab{},ad{},bd{},coast{};
            double sum=0,vertical=0,den=0,base=.5*(1.-edge);
            double odd=.75*(1.-edge*edge),even=1.25*edge*(1.-edge*edge);
            for(int j=0;j<side;++j)for(int i=0;i<side;++i){
                int index=(j+1)*pitch+i+1;
                Pt sample=Pt{source[0][index],source[1][index],source[2][index]}-first;
                uniform=uniform&&(sample.x==0&&sample.y==0&&sample.z==0);
                if(!ground){
                    if(!uniform)return;
                    continue;
                }
                double l=(i+.5)*(2./side)-1,m=(j+.5)*(2./side)-1;
                double h=1-std::abs(l)-std::abs(m),f=std::max(0.,-h);
                l-=std::copysign(f,l);m-=std::copysign(f,m);
                double k=1./std::sqrt(l*l+h*h+m*m),weight=k*k*k;
                l*=k;m*=k;h*=k;
                // Orthogonalise the horizon step against the three
                // smooth degrees before estimating its RGB coefficient.
                double mu=l*axis.x+h*axis.y+m*axis.z;
                double t=std::clamp(.5+(mu-edge)*12.5,0.,1.);
                double sky=t*t*(3.-2.*t);
                double residual=sky-(base+odd*mu+even*.5*(3*mu*mu-1));
                den+=weight*residual*(sky-base);
                sample=sample*weight;
                coast=coast+sample*residual;
                sum+=weight;vertical+=weight*h*h;c=c+sample;
                a=a+sample*l;b=b+sample*h;d=d+sample*m;
                aa=aa+sample*(l*l);bb=bb+sample*(h*h);dd=dd+sample*(m*m);
                ab=ab+sample*(l*h);ad=ad+sample*(l*m);bd=bd+sample*(h*m);
            }
            if(uniform||!ground){mean=first.f();return;}
            Pt step=coast*(1./std::max(1.e-6,den));
            jump=step.f();
            c=c*(1./sum);
            mean=(first+c-step*base).f();
            auto linear=[&](Pt value,double u){return (value*(3./sum)-step*(odd*u)).f();};
            x=linear(a,axis.x);y=linear(b,axis.y);z=linear(d,axis.z);
            double bias=7.5*vertical/sum,sideBias=(7.5-bias)*.5;
            auto diagonal=[&](Pt value,double u,double offset){
                return (value*(7.5/sum)-c*offset-step*(even*.5*(3*u*u-1))).f();
            };
            xx=diagonal(aa,axis.x,sideBias);yy=diagonal(bb,axis.y,bias);zz=diagonal(dd,axis.z,sideBias);
            auto crossTerm=[&](Pt value,double u,double v){return (value*(15./sum)-step*(even*3*u*v)).f();};
            xy=crossTerm(ab,axis.x,axis.y);xz=crossTerm(ad,axis.x,axis.z);yz=crossTerm(bd,axis.y,axis.z);
        }
        // A projected GGX slope has CDF (1+x/sqrt(x*x+s*s))/2.
        // Project the differential of reflection onto the vertical:
        // |mu*up - n.y*ray|^2. The finite-width and visible-normal
        // terms fit angular quadrature over the sphere, independent of
        // the scene. The admissible arc ends where n.l reaches zero.
        F visible(V ray,V n,F a)const{
            F mu=sat(dot(ray,n)),ny=dot(n,V(up)),ry=dot(ray,V(up));
            F a2=sq(a),slope=hi(0.f,sq(mu)+sq(ny)-2*mu*ny*ry);
            F k=a/hi(.00001f,a+mu);
            F dev=5.470715f-9.15115f*a+.115996f*mu;
            F shift=2.205304f+.174069f*k-2.20372f*a;
            F tail=5.3379f+1.10354f*mu;
            F centre=ry+shift*a*k*(ny-mu*ry);
            F spread=.00041f+a2*hi(.002f,dev*slope+tail*a2);
            F extent=sqrtF(1-sq(ny));
            auto cdf=[&](F t){return t/sqrtF(sq(t)+spread);};
            F bottom=cdf(centre+sel(ny>0,extent,F(1)));
            F top=cdf(centre-sel(ny<0,extent,F(1)));
            return sat((cdf(centre-cut)-top)/hi(.00001f,bottom-top));
        }
        V incident(V ray,V n,F rough)const{
            F a=sq(sat(rough));
            V m=mix(ray,n,a)*(1-.39f*a);
            V low=V(mean)+(V(x)+V(xx)*m.x+V(xy)*m.y+V(xz)*m.z)*m.x
                +(V(y)+V(yy)*m.y+V(yz)*m.z)*m.y+(V(z)+V(zz)*m.z)*m.z;
            return radiometry::positiveLight(low+V(jump)*visible(ray,n,a));
        }
    } horizon;
    IN_YARD explicit Observatory(const Camera& c,bool local,const Axes* frame=nullptr)
#ifdef PART_YARD
    {
        using namespace colonies;
        ::ephemeris::Scope clock(c.nearBody>=0?c.nearBody : ::ephemeris::body(),yard::shutter(c));
        primaryRadius=float(::ephemeris::sun().mainAngle);
        companionRadius=float(::ephemeris::sun().amberAngle);
        radiometry::Context fallback;
        Camera datum=c;
        if(frame||(local&&c.nearBody>=0&&c.nearBody<=4&&c.nearBody!=2)){
            Pt origin;
            if(frame)origin=frame->base;
            else if(c.nearBody==0)origin=civic::haven::up*10.00779;
            else if(c.nearBody==1)origin=Up*(16.+altitude);
            else{
                const auto& lot=geo::terrace::sites[c.nearBody-2];
                origin=basis(lot.up)*((lot.radius+lot.level)*1.e-6);
            }
            datum.nearEye[0]=origin.x;datum.nearEye[1]=origin.y;datum.nearEye[2]=origin.z;
            datum.pos=(point(world[c.nearBody].pos)+origin).f();
            site=std::make_unique<Site>();
        }
        if(!site&&!local&&radiometry::Context::resolved())deck=std::make_unique<radiometry::Context>();
        auto& ctx=site?site->air:deck?*deck:fallback;
        ctx.prepare(datum,c.nearBody);
        std::unique_ptr<PlanetProbe> planet;
        if(PlanetProbe::possible(c,local))planet=std::make_unique<PlanetProbe>(c,ctx,side);
        auto axis=[&](Pt global){
            if(frame)return Pt{frame->x.dp(global),frame->y.dp(global),frame->z.dp(global)};
            if(!local)return global;
            if(c.nearBody==0)return coastLocal(global);
            if(c.nearBody==1)return colonies::local(global);
            return lotLocal(c.nearBody,global);
        };
        V ax(axis({1,0,0}).f()),ay(axis({0,1,0}).f()),az(axis({0,0,1}).f());
        if(site){site->x=ax;site->y=ay;site->z=az;}
        auto sample=[&](V dir){
            V n(dot(dir,ax),dot(dir,ay),dot(dir,az));
            return ctx.radiance(ctx.eye,n,n,.121f,!site&&!deck,site&&!planet);
        };
        // Odd and diagonal quadratic moments preserve all six axial
        // diffuse values and the affine functions of the local sky.
        auto xp=sample(V(1,0,0)),xn=sample(V(-1,0,0)),
             yp=sample(V(0,1,0)),yn=sample(V(0,-1,0)),
             zp=sample(V(0,0,1)),zn=sample(V(0,0,-1));
        main=xp.key;rim=xp.secondary;
        linearX=(xp.diffuse-xn.diffuse)*.5f;
        linearY=(yp.diffuse-yn.diffuse)*.5f;
        linearZ=(zp.diffuse-zn.diffuse)*.5f;
        quadX=(xp.diffuse+xn.diffuse)*.5f;
        quadY=(yp.diffuse+yn.diffuse)*.5f;
        quadZ=(zp.diffuse+zn.diffuse)*.5f;
        if(site&&ctx.environment&&!planet){
            // Rotate the off-diagonal cosine moments from the weather
            // chart into the surface chart. Six axial samples already
            // provide the constant, diagonal and first-order terms.
            auto& e=ctx.environment->diffuse;
            auto off=[&](V a,V b){
                return V(e[4])*(2.f*a.x*b.x)+V(e[5])*(2.f*a.y*b.y)
                    +V(e[6])*(a.x*b.y+a.y*b.x)+V(e[7])*(a.y*b.z+a.z*b.y)
                    +V(e[8])*(a.z*b.x+a.x*b.z);
            };
            V u(ax.x,ay.x,az.x),v(ax.y,ay.y,az.y),w(ax.z,ay.z,az.z);
            F altitude=len(ctx.eye)-world[ctx.body].radius;
            F local=smooth(.049f,.003f,absF(altitude-.00805f));
            xy=off(u,v)*local;xz=off(u,w)*local;yz=off(v,w)*local;
            resolved=true;
        }
        // An octahedral atlas with one guard texel at each boundary.
        // Generate the interior in whole SIMD blocks, then mirror its
        // four borders so bilinear draws cross the cut continuously.
        constexpr int lanes=int(sizeof(F)/4);
        static_assert(side%lanes==0);
        alignas(64) float ix[lanes];
        for(int i=0;i<lanes;i++)ix[i]=float(i);
        F lane;
        std::memcpy(&lane,ix,sizeof(F));
        auto texel=[&](int x,int y){
            F a=((float(x)+.5f)+lane)*(2.f/side)-1;
            F b=((float(y)+.5f)*(2.f/side))-1;
            F h=1-absF(a)-absF(b);
            F r=hi(0,-h);
            return V(a-signCopy(r,a),h,b-signCopy(r,b));
        };
        // Every thread that waits for these hulls traces packets of the
        // ground. They are laid down and summed below in the old order.
        std::vector<PlanetProbe::Packet> traced;
        if(planet){
            constexpr int packets=side*side/lanes;
            traced.resize(packets);
            std::atomic<int> next{0};
            const foliage::Field field=foliage::flux;
            const auto calendar=::ephemeris::solarFrameNow;
            const double when=yard::shutter(c);
            const std::function<void()> work=[&]{
                int k=next.fetch_add(1,std::memory_order_relaxed);
                if(k>=packets)return;
                struct Lamp {
                    foliage::Field saved=foliage::flux;
                    explicit Lamp(const foliage::Field& f){foliage::flux=f;}
                    ~Lamp(){foliage::flux=saved;}
                } lamp(field);
                ::ephemeris::SolarScope sun(calendar);
                ::ephemeris::bind(c.nearBody,when);
                for(;k<packets;k=next.fetch_add(1,std::memory_order_relaxed)){
                    const V raw=texel(k*lanes%side,k*lanes/side);
                    traced[size_t(k)]=planet->look(norm(raw),raw,side);
                }
            };
            Hands::share(work);
        }
        for(int y=0;y<side;y++)for(int x=0;x<side;x+=lanes){
            V raw=texel(x,y),dir=norm(raw);
            V v;
            if(planet){
                const auto& ray=traced[size_t((y*side+x)/lanes)];
                planet->integrate(ray.planet,ray.ray,ray.solid);
                v=ray.planet;
            }else v=sample(dir).specular;
            if(planet&&planet->weight<1)v=mix(sample(dir).specular,v,planet->weight);
            int k=(y+1)*pitch+x+1;
            std::memcpy(&image[0][k],&v.x,sizeof(F));
            std::memcpy(&image[1][k],&v.y,sizeof(F));
            std::memcpy(&image[2][k],&v.z,sizeof(F));
        }
        if(planet){
            const auto& q=*planet;
            auto blend=[&](V a,Pt b){return q.weight<1?mix(a,V(b.f()),q.weight):V(b.f());};
            linearX=blend(linearX,q.X);linearY=blend(linearY,q.Y);linearZ=blend(linearZ,q.Z);
            quadX=blend(quadX,q.C+q.XX);quadY=blend(quadY,q.C+q.YY);quadZ=blend(quadZ,q.C+q.ZZ);
            xy=V(q.XY.f())*q.weight;xz=V(q.XZ.f())*q.weight;yz=V(q.YZ.f())*q.weight;
            resolved=true;
        }
        Pt relative{ctx.eye.x.v[0],ctx.eye.y.v[0],ctx.eye.z.v[0]};
        bool ground=site&&ctx.body>=0&&!planet;
        double edge=0.;
        if(ground&&(ctx.body==1||ctx.body==2)){
            double scale=world[ctx.body].radius/std::max(1.e-9,relative.size());
            edge=-std::sqrt(std::max(0.,1.-scale*scale));
            if(edge<-.75)ground=false;
        }
        horizon.project(image,ground?axis(relative.unit()).unit():Pt{},edge,ground);
        for(auto& channel:image){
            for(int i=1;i<=side;i++){
                int k=side+1-i;
                channel[i]=channel[pitch+k];
                channel[pitch*(side+1)+i]=channel[pitch*side+k];
                channel[pitch*i]=channel[pitch*k+1];
                channel[pitch*i+side+1]=channel[pitch*k+side];
            }
            channel[0]=channel[pitch*side+side];
            channel[side+1]=channel[pitch*side+1];
            channel[pitch*(side+1)]=channel[pitch+side];
            channel[count-1]=channel[pitch+1];
        }
    }
#else
    ;
#endif
    inline V ambient(V n)const{
        V result=(linearX+quadX*n.x)*n.x+(linearY+quadY*n.y)*n.y+(linearZ+quadZ*n.z)*n.z;
        if(resolved)result=result+xy*(n.x*n.y)+xz*(n.x*n.z)+yz*(n.y*n.z);
        return radiometry::positiveLight(result);
    }
    inline V lookup(V d)const{
        F k=1/hi(1.e-6f,absF(d.x)+absF(d.y)+absF(d.z));
        F p=d.x*k,q=d.z*k;
        F x=sat(.5f+.5f*sel(d.y<0,signCopy(1-absF(q),p),p))*side+.5f;
        F y=sat(.5f+.5f*sel(d.y<0,signCopy(1-absF(p),q),q))*side+.5f;
        I offset=addi(toI(x),muli(toI(y),pitch));
        F u=frac(x),v=frac(y);
        // Flat polished faces often stay inside a single bilinear cell.
        // Broadcast the four corners without changing interpolation order.
        F cell=toF(offset);
        if(all(absF(cell-cell.v[0])<.5f)){
            unsigned k=unsigned(cell.v[0]);
            auto interpolate=[&](const float* base){
                return mix(mix(base[k],base[k+1],u),mix(base[k+pitch],base[k+pitch+1],u),v);
            };
            return V(interpolate(image[0]),interpolate(image[1]),interpolate(image[2]));
        }
        auto read=[&](const float* base,I at){
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(at,base,4));
#else
            return F(_mm512_i32gather_ps(base,at,4));
#endif
        };
        auto interpolate=[&](const float* base){
            return mix(mix(read(base,offset),read(base+1,offset),u),
                       mix(read(base+pitch,offset),read(base+pitch+1,offset),u),v);
        };
        return V(interpolate(image[0]),interpolate(image[1]),interpolate(image[2]));
    }
    // Directional single-scatter GGX response under a unit white field.
    // F0 and Schlick's fifth-power tail have different hemispherical
    // integrals. The stretched angular coordinate resolves the moving
    // grazing peak even for very polished materials. Coefficients fit
    // correlated Smith quadrature over NoV and alpha = roughness^2.
    struct Response {V first,returning;};
    static inline Response integrate(V base,F v,F rough){
        F a=sq(sat(rough)),t=a/(a+v);
        F p=.065048f+t*(8.607323f+t*(-18.669825f+10.328323f*t))
            +a*(-4.011747f+1.542421f*a+5.475989f*t)
            +v*(.027685f+.603386f*v+a*(8.559638f-4.946031f*a));
        F lost=sat(sq(t)*(1-t)*p);
        F tail=pow5(1-v)+a*(a*(9.747947f+v*(-28.813002f+v*(28.227192f-9.199830f*v))
            +a*(.827117f-.857546f*v))+.019477f*sq(v));
        F den=1+a*(t*(21.378923f-4.469868f*t)+.212665f+a*(-18.011002f+262.01448f*a)
            +v*(-7.202216f-64.411324f*a+26.069975f*v));
        V f(sat(base.x),sat(base.y),sat(base.z));
        V once=mix(f,V(1),sat(tail/hi(.5f,den)))*(1-lost);
        // Return the trapped fraction through the rough hemisphere.
        // Two additional Fresnel events bound escaping energy. A white
        // conductor in a uniform field returns exactly the incident flux.
        V average=mix(f,V(1),F(1.f/21.f));
        return {once,average*average*lost};
    }
    // Conserving split between a diffuse substrate and the reflected
    // environment. The two stars are separate directional sources.
    template<class Next>
    inline V finish(Metal& m,V key,V secondary,V reflected,F rough,F visibility,F film,F occlusion,
                    const paths::Scene* scene,const colonies::Surface& s,F footprint,const paths::BounceMap* map,int x,int y,Next&& receiver,const paths::Contact* bounce=nullptr,
                    const Opening* window=nullptr,F cabin=F(-1),const Laminate* pane=nullptr,
                    const V* reflectedPower=nullptr)const{
        V keyLight=main,fill=rim,secondFlux=rim;
        V irradiance=ambient(m.n),broad(0);
        const unsigned treatment=window?Opening::options():0;
        V shift(0),mirrorNormal=m.n;
        if(treatment){
            // Specular light sees the plane of the pane. Chamfers and
            // gasket normals belong to the opaque fraction of this pixel.
            V n=unitOrZero(s.n);
            F cos=dot(m.ray,n);
            if(treatment&1){
                // Inside the clear opening preserve the actual bow of
                // the pane. Resolve its perimeter against the pane plane.
                F clear=smooth(.93f,.99f,window->coverage);
                V glazing=unitOrZero(mix(n,m.n,clear));
                mirrorNormal=sel(window->coverage>.001f,glazing,m.n);
                reflected=m.ray-mirrorNormal*(2*dot(m.ray,mirrorNormal));
            }
            // A reflected ray exits the mouth of a recess at the sum
            // of the inward and outward tangential displacements.
            if(treatment&2)
                shift=(m.ray-n*cos)*(2*window->reach);
        }
        V spec=irradiance;
        if(!map||!map->cache||treatment||any((s.skin>0)&(rough<.675f))){
            V disks(0);
            if((site||deck)&&radiometry::Context::resolved()){
                V point=scene?scene->eye+m.ray*mask(s.t,s.skin>0):bounce?bounce->point:V(0);
                disks=(site?site->air.disks(site->position(point),site->global(reflected),rough):
                                deck->disks(deck->fromEye(point),reflected,rough));
            }
            F finish=rough,opaque=1;
            if(treatment&4){
                finish=sel(window->coverage>0,window->finish,rough);
                opaque=1-window->coverage;
            }
            F broadFraction=opaque*smooth(.14f,.83f,finish);
            if(horizon.uniform)spec=V(horizon.mean);
            else if(horizon.local){
                F fraction=opaque*smooth(.13f,.29f,finish);
                if(!any(fraction>0))spec=lookup(reflected);
                else{
                    spec=horizon.incident(reflected,mirrorNormal,finish);
                    if(any(fraction<1)){
                        V prior=lookup(reflected);
                        spec=sel(fraction<1,mix(prior,spec,fraction),spec);
                    }
                }
            }else spec=mix(lookup(reflected),ambient(reflected),broadFraction);
            spec=spec+disks*(1-broadFraction);
        }
        auto* source=scene?scene:bounce?bounce->scene:nullptr;
        const bool convoy=deck&&any((s.skin>30.f*64.f)&(s.skin<85.f*64.f));
        if(source&&(site||source->secondary||source->mobile||convoy)){
            V point=scene?scene->eye+m.ray*mask(s.t,s.skin>0):bounce->point;
            if(site){
                auto value=site->receive(point);
                keyLight=value.key;fill=value.secondary;
            }else if(convoy)FleetLight::incident(*deck,point,s.skin,keyLight,fill);
            secondFlux=fill;
            if((source->secondary||source->mobile)&&any((s.skin>0)&(maxComp(fill)>0)&(dot(m.n,secondary)>0)))
                fill=fill*source->companion(point,unitOrZero(s.n),footprint);
        }
        V direct(0);
        if(any((visibility>0)&(maxComp(keyLight)>0)))
            direct=m.light<Metal::star>(key,primaryRadius)*keyLight*visibility;
        if(any(maxComp(fill)>0))
            direct=direct+m.light<Metal::star>(secondary,companionRadius)*fill;
        F other=pane?hi(0.f,film-pane->coverage):film;
        auto response=integrate(mix(m.f0,V(.208f),other*.54f),m.nv,rough);
        if(pane){
            V estimate=schlick(Laminate::normal(),m.nv);
            V correction=(pane->returned-estimate)*pane->coverage;
            V value=clamp(response.first+correction),limit=V(1)-response.returning;
            response.first=V(lo(value.x,limit.x),lo(value.y,limit.y),lo(value.z,limit.z));
        }
        // The narrow receiver lobe has roughness 0.265. A bare surface
        // should be fully on that lobe by this width. A covering film
        // keeps the sharp interface visible above a rough substrate.
        F focused=pane?pane->sharp:F(1.f);
        F polished=focused*smooth(.302f,.196f,rough+.037f*sat(1-2*film));
        auto exterior=cabin<0;
        F openGloss=1.f,slope=0.f;
        V closeGloss(0);
        if(scene&&scene->ready()&&map&&map->cache&&any(exterior&(s.skin>0))){
            V p=scene->eye+m.ray*mask(s.t,s.skin>0);
            F small=mask(smooth(2.31f,.83f,maxComp(absV(s.extents))),s.skin>0);
            F matte=hi(m.nonmetal,hi(smooth(.47f,.675f,rough),smooth(.00052f,.002f,maxComp(response.returning))));
            F gloss=(1-polished)*smooth(.675f,.47f,rough);
            V change=map->query(x,y,p,m.n,*scene,*this,receiver,&broad,matte,gloss,small,rough,&slope);
            irradiance=radiometry::positiveLight(irradiance+mask(change*sat(8*matte),exterior));
            broad=mask(broad,exterior);
        }
        // The local light return belongs to the receiver. Give it
        // the same material response and near-contact mask as skylight.
        if(reflectedPower)irradiance=irradiance+*reflectedPower;
        // A mirror or transmitted ray sees the same neighbourhood at its
        // actual hit. A broad probe never recursively samples the field.
        auto* local=map?map->contacts.get():bounce?bounce->local:nullptr;
        if(source&&local&&any(exterior&(s.skin>0))){
            V p=scene?scene->eye+m.ray*mask(s.t,s.skin>0):bounce->point;
            F range=scene?s.t:len(p-source->eye);
            F near=mask(smooth(105.f,65.f,range)*smooth(.31f,.095f,footprint),exterior&(s.skin>0));
            if(any(near>.0001f)){
                V normal=unitOrZero(s.n);
                auto close=local->query(*source,p,normal,reflected,rough,footprint,near,
                                         key,secondary,keyLight,secondFlux);
                auto shaded=(close.openness<1.f)|(close.gloss<1.f);
                if(any(shaded)){
                    V tangent=close.direction-normal*dot(normal,close.direction);
                    V bent=unitOrZero(m.n-tangent*1.35f);
                    V indirect=irradiance*close.diffuse+close.sunlit;
                    V sky=ambient(m.n);
                    V open=radiometry::positiveLight(irradiance+
                            (ambient(bent)-sky)*sat(maxComp(irradiance)/hi(.00001f,maxComp(sky))));
                    irradiance=sel(shaded,open*(close.openness-slope*close.profile)+indirect,irradiance);
                    openGloss=1.f-(1.f-close.gloss)*(1.f-polished);
                    closeGloss=indirect*((1.f-openGloss)/hi(.0001f,1.f-close.openness));
                    if(!map)spec=spec*openGloss+closeGloss;
                }
            }
        }
        // An in-vehicle field follows the articulated rig. World-relative
        // probes otherwise alternate between the road and the seat here.
        irradiance=irradiance*sel(exterior,F(1.f),cabin);
        V weight=response.first;
        V diffuse=irradiance*(m.albedo*(V(1)-weight-response.returning)*m.nonmetal+response.returning);
        if(scene&&scene->ready()){
            F sharp=(map&&map->cache)?polished:focused*smooth(.427f,.273f,rough);
            F shine=sharp*smooth(.039f,.141f,maxComp(weight)+film*.31f);
            shine=shine*smooth(1.38f,.46f,footprint);
            F jamb=0;
            if(treatment){
                F fraction=window->coverage;
                if(treatment&4){
                    F sharpFrame=smooth(.302f,.196f,window->finish);
                    // Integrate the frame and the clear area separately.
                    // Their material weights are already area fractions.
                    F energy=mix(sharpFrame,pane?pane->clear:F(1.f),fraction);
                    F angular=smooth(.039f,.141f,maxComp(weight)+film*.31f);
                    F gain=energy*angular*smooth(1.38f,.46f,footprint);
                    if(treatment&16){
                        // Roll the unresolved fraction smoothly into the broad
                        // field as individual room jambs contract below a ray.
                        F open=fraction*window->escape;
                        F resolved=smooth(.01f,.173f,open)*smooth(1.29f,.42f,footprint);
                        gain=gain*resolved;
                    }
                    if(treatment&32){
                        // Once a single sample straddles both edges of a
                        // mullion transfer its energy to the rough lobe.
                        F resolved=smooth(.236f,.082f,footprint);
                        gain=mix(shine,gain,resolved);
                    }
                    shine=sel(fraction>.001f,gain,shine);
                }
                if(treatment&2){
                    jamb=fraction*(1.f-window->escape);
                    shine=mask(shine,jamb<.99999f);
                }
            }
            // For an almost vanishing polished component, move its last
            // fraction smoothly into the incident field before tracing.
            F energy=shine*maxComp(weight)*occlusion;
            shine=shine*smooth(.00005f,.00018f,energy);
            auto lanes=(s.skin>0)&(shine>.0001f)&(dot(reflected,m.n)>.001f);
            if(any(lanes)){
                F t=mask(s.t,lanes);
                V geom=unitOrZero(s.n);
                F far=lo(3100.f,114.f/hi(.037f,sq(rough)));
                // Specular transport preserves a pixel's cone on a flat
                // pane. Add a material-dependent width in quadrature,
                // rather than imposing a multi-pixel minimum on glass.
                F width=footprint/hi(.001f,t);
                F scatter=mix(.731f,.042f,sat(film));
                F angle=lo(.025f,sqrtF(sq(width)+sq(sq(rough)*scatter)));
                if(treatment&8){
                    // Half-power cone of polished laminated glass plus
                    // the projected angular width of a physical pixel.
                    F prism=lo(.016f,sqrtF(sq(width)+sq(.00034f)));
                    if(treatment&32)
                        prism=mix(angle,prism,smooth(.236f,.082f,footprint));
                    angle=sel(window->coverage>.001f,prism,angle);
                }
                struct Ray{V start,beam;};
                auto launch=[&](V beam,F travel,V eyeRay){
                    V start=scene->eye+eyeRay*travel+geom*(.00164f+travel*.00000072f);
                    if(treatment&2)start=start+shift;
                    return Ray{start,beam};
                };
                auto gather=[&](Ray ray,F limit,F footprint,F angle,V spec,F shine) __attribute__((noinline)) {
                    V start=ray.start,beam=ray.beam;
                    auto sample=limit>0;
                    F far=hi(.0001f,limit);
                    colonies::Surface child(limit);
                    F density=scene->trace<true>(child,start,beam);
                    auto covered=sample&(child.skin>0);
                    V light=spec;
                    if(any(covered)){
                        F range=mask(child.t,covered);
                        V point=start+beam*range;
                        F width=footprint+range*angle;
                        F visible=scene->visibility(point,unitOrZero(child.n),width);
                        V reflectedLight=paths::receive(receiver,*scene,child,beam,width,visible,point,local);
                        light=sel(covered,mix(spec,reflectedLight,shine*smooth(1.f,.69f,range/far)),spec);
                    }
                    if(scene->visit&&any(density>0)){
                        auto reveal=[&]() __attribute__((noinline)) {
                            auto q=density>0;
                            colonies::Surface back(mask(far,q));
                            scene->trace<true>(back,start,beam,true);
                            auto selected=q&(back.skin>0);
                            V led=spec;
                            if(any(selected)){
                                F range=mask(back.t,selected);
                                V point=start+beam*range;
                                F width=footprint+range*angle;
                                F visible=scene->visibility(point,unitOrZero(back.n),width);
                                V reflectedLight=paths::receive(receiver,*scene,back,beam,width,visible,point,local);
                                led=sel(selected,mix(spec,reflectedLight,shine*smooth(1.f,.69f,range/far)),spec);
                            }
                            return led;
                        };
                        light=sel(density>0,mix(light,reveal(),density),light);
                    }
                    return light;
                };
                static const bool integrate=[](){
                    const auto* arg=std::getenv("PERI_HABITAT_SPECULAR_AA");
                    return !arg||(arg[0]=='2'&&!arg[1]);
                }();
                F cosine=dot(m.ray,geom);
                // The front air boundary is the high-frequency image.
                // Wider buried reflections and brushed finishes already
                // integrate angular extent in the transported cone.
                F sharpEnergy=pane?mix(energy,lo(energy,pane->front*occlusion),pane->coverage):energy;
                F resolved=smooth(4.f,1.5f,angle/hi(1.e-6f,width));
                F amount=mask(resolved*smooth(.036f,.097f,shine)*smooth(.015f,.075f,-cosine)*smooth(.051f,.096f,sharpEnergy),
                              lanes&((s.kind<.5f)|(absF(s.kind-3)<.5f))&(t>.02f));
                if(integrate&&any(amount>0)){
                    // A finite pixel illuminates a patch of glass. Move
                    // each ray origin onto that plane rather than broadening
                    // a point sample or filtering the completed image.
                    V lateral=cross(geom,m.ray);
                    V e1=unitOrZero(sel(dot(lateral,lateral)>1.e-7f,lateral,
                        cross(m.ray,sel(absF(m.ray.y)<.8f,V(0,1,0),V(1,0,0)))));
                    V e2=cross(m.ray,e1);
                    // Close the aperture continuously as the reflected
                    // energy vanishes. The first path is the original ray
                    // for every partially occupied packet outside the lobe.
                    F pixel=amount*footprint/hi(.0001f,t);
                    V step=(e2-e1)*(pixel*.288675135f);
                    auto aperture=amount>0;
                    auto edge=[&](V ray,bool first){
                        V eyeRay=unitOrZero(ray);
                        V beam=eyeRay-mirrorNormal*(2*dot(eyeRay,mirrorNormal));
                        F a=t*cosine/lo(-.001f,dot(eyeRay,geom));
                        if(first)return launch(sel(aperture,beam,reflected),sel(aperture,a,t),
                                               sel(aperture,eyeRay,m.ray));
                        return launch(beam,a,eyeRay);
                    };
                    auto front=edge(m.ray+step,true),back=edge(m.ray-step,false);
#ifdef __AVX512F__
                    // A partially covered pair can share one complete
                    // traversal and material evaluation. Pack low and high
                    // ends independently, then restore both sample orders.
                    if(__builtin_popcount(unsigned(lanes))+__builtin_popcount(unsigned(aperture))<=16){
                        auto reverse=[](F a){
                            return F(_mm512_permutexvar_ps(_mm512_setr_epi32(15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0),a.v));
                        };
                        auto pack=[&](F a,F b){
                            F high=reverse(_mm512_maskz_compress_ps(aperture,b.v));
                            return F(_mm512_mask_compress_ps(high.v,lanes,a.v));
                        };
                        auto both=[&](V a,V b){return V(pack(a.x,b.x),pack(a.y,b.y),pack(a.z,b.z));};
                        auto unpack=[&](V v,bool second){
                            auto get=[&](F a){return F(_mm512_maskz_expand_ps(second?aperture:lanes,second?reverse(a).v:a.v));};
                            return V(get(v.x),get(v.y),get(v.z));
                        };
                        Ray rays{both(front.start,back.start),both(front.beam,back.beam)};
                        V light=gather(rays,pack(far,far),pack(footprint,footprint),pack(angle,angle),
                                       both(spec,spec),pack(shine,shine));
                        V a=unpack(light,false),b=unpack(light,true);
                        spec=sel(lanes,sel(aperture,(a+b)*.5f,a),spec);
                    }else
#endif
                    {
                        V a=gather(front,mask(far,lanes),footprint,angle,spec,shine);
                        V b=gather(back,mask(far,aperture),footprint,angle,spec,shine);
                        spec=sel(aperture,(a+b)*.5f,a);
                    }
                }else spec=gather(launch(reflected,t,m.ray),mask(far,lanes),footprint,angle,spec,shine);
            }
            if(treatment&2)spec=mix(spec,irradiance*.123f,jamb);
        }
        if(map&&map->cache){
            // Very broad reflection paths reuse the traced incoming
            // hemisphere at this receiver. Replace the gloss estimate,
            // never add a second copy of the incident radiance.
            F blur=1-polished;
            F scatter=smooth(.47f,.675f,rough);
            spec=sel(rough<.675f,mix(radiometry::positiveLight(spec+broad*blur)*openGloss+closeGloss,irradiance,scatter),irradiance);
        }
        V mirror=spec*weight;
        return (direct+(diffuse+mirror)*occlusion)*1.59f;
    }
};
}
