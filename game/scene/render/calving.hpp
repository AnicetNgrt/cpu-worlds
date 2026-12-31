#pragma once
#include "parts.hpp"
// Included inside peri::geo::loft::Air. Positions, speeds, acceleration
// and time in this file are in metres, seconds and body-centred axes.
    skylight::Expansion overcast{};
    static constexpr double glacierGravity=8.18;
    struct Icefall {
        static constexpr int ticks=56;
        struct State {
            D center{},velocity{};
            double hit=0,clearance=0;
        };
        D at{},forward{},side{};
        double size=0,dt=0,span=0,drop=0;
        unsigned seed=0;
        int tier=0;
        State path[ticks+1];
        // Normal impulse and Coulomb friction against the actual ice
        // relief. Only wavelengths wider than the moving packet control
        // the contact plane, but the floor uses the full height field.
        void release(const Source& site,unsigned tag,double cell){
            at=site.root;tier=site.tier;seed=tag;
            D up=site.up;
            side=up.cross(site.slope).unit();
            forward=(site.slope*(-1.)+side*((sample01(tag+2)-.5)*.134)).unit();
            side=up.cross(forward).unit();
            const double time=std::sqrt(cell/glacierGravity);
            dt=time*(2.76/ticks);
            size=(.021+.025*sample01(tag+3))*cell*1.55;
            double radius=planets[4][0]*1.e6;
            D center=at+up*size;
            D velocity=forward*((.091+.183*sample01(tag+7))*cell/time);
            double energy=velocity.scalar(velocity);
            double start=radius+site.elevation+size;
            double friction=.134+.093*sample01(tag+11),restitution=.18+.121*sample01(tag+13);
            path[0]={center,velocity,0,0};
            int last=0;
            drop=0;
            for(int j=1;j<=ticks;++j){
                D gravity=up*(-glacierGravity);
                D trial=center+velocity*dt+gravity*(.5*dt*dt);
                D incoming=velocity+gravity*dt;
                D radial=trial.unit();
                Frame ground;
                ground.init(4,radial.x,radial.y,radial.z);
                double shell=radius+ground.scalarHeight*1.e6;
                double trialHeight=length(trial);
                double clearance=trialHeight-shell-size;
                double impulse=0;
                if(clearance<0){
                    D slope{};
                    for(int i=0;i<14-site.tier;++i)slope=slope+point(ground.layers[i].gradient);
                    if(iceplates::enabled&&ground.bedOffset==0.f)
                        slope=slope+point(ground.sheet.contactSlope(float(size)));
                    D n=(radial*(1.+slope.scalar(radial))-slope).unit();
                    double vn=incoming.scalar(n);
                    // A convex contact can be sliding or eject part of
                    // the payload in a short rebound.
                    if(vn<0){
                        D parallel=incoming-n*vn;
                        impulse=-vn*(1+restitution);
                        double drag=std::max(0.,1-friction*impulse/(1.e-9+length(parallel)));
                        incoming=parallel*drag+n*(-vn*restitution);
                    }
                    trialHeight=shell+size;
                    trial=radial*trialHeight;
                    clearance=0;
                }
                // A step-up can never supply energy to a falling block.
                double dropHere=start-trialHeight;
                double budget=energy+2*glacierGravity*dropHere;
                if(budget<=0||length(trial-at)>1.323*cell)break;
                double speed2=incoming.scalar(incoming);
                if(speed2>budget)incoming=incoming*std::sqrt(budget/speed2);
                velocity=incoming;center=trial;
                energy=velocity.scalar(velocity)-2*glacierGravity*dropHere;
                drop=std::max(drop,dropHere);
                last=j;
                path[j]={center,velocity,impulse,clearance};
                if(j>4&&speed2<cell*glacierGravity*.00053&&clearance<=0)break;
            }
            span=last*dt;
        }
        // The chord joining two contact sites can cross the ice between
        // them. Restore the actual radial bearing at the exposure, keeping
        // all impulses and velocities on the physical integration clock.
        static double contact(D& center,D radial,double bearing){
            Frame ground;
            ground.init(4,radial.x,radial.y,radial.z);
            double shell=(planets[4][0]+ground.scalarHeight)*1.e6+bearing;
            double clearance=length(center)-shell;
            if(clearance<0)center=radial*shell;
            return std::max(clearance,0.);
        }
        // Distance to the first of the same seven pairs of ice facets
        // along gravity. Rotating a thin axis towards the ground changes
        // the contact length. No observer direction enters this test.
        static double bearing(D radial,D a,D b,double phase,double size){
            D c=a.cross(b);
            double x=radial.scalar(a),y=radial.scalar(b),z=radial.scalar(c);
            double m=std::max(std::abs(x)/(.618+.308*phase),std::abs(y));
            m=std::max(m,std::abs(z)/(.534+.274*phase));
            m=std::max(m,std::abs(.754*x+.577*y+.314*z)/.961);
            m=std::max(m,std::abs(.649*y-.619*x+.441*z)/.889);
            m=std::max(m,std::abs(.751*z+.648*x-.127*y)/.798);
            m=std::max(m,std::abs(.332*x+.471*y-.817*z)/.743);
            return size/m;
        }
        State atTime(double elapsed,bool bearingAtCenter=true)const{
            if(elapsed>=span)return path[int(std::lround(span/dt))];
            double t=std::max(0.,elapsed)/dt;
            int k=std::clamp(int(t),0,ticks-1);
            double f=t-k,g=1-f;
            const auto& a=path[k];
            const auto& b=path[k+1];
            // Velocities limit oscillation when hitting the floor.
            D delta=b.center-a.center;
            D arc=(a.velocity*dt-delta)*g+(delta-b.velocity*dt)*f;
            D center=a.center+delta*f+arc*(f*g);
            double clearance=a.clearance*g+b.clearance*f;
            if(iceplates::enabled&&bearingAtCenter&&f>0&&g>0)
                clearance=contact(center,center.unit(),size);
            return {center,a.velocity*g+b.velocity*f,a.hit*g+b.hit*f,clearance};
        }
    };
    static const Icefall& slide(const Source& site,unsigned seed,double cell){
        static thread_local std::unique_ptr<Icefall[]> bank;
        // Four release epochs can occupy a set. A release trajectory
        // is deterministic, so eviction affects only the next cache miss.
        static thread_local unsigned hand[128]{};
        if(!bank)bank.reset(new Icefall[512]);
        unsigned set=mixHash(seed)&127;
        for(unsigned n=0;n<4;++n){
            const auto& entry=bank[4*set+n];
            if(entry.seed==seed&&entry.tier==site.tier&&entry.at.x==site.root.x&&
               entry.at.y==site.root.y&&entry.at.z==site.root.z)return entry;
        }
        auto& fall=bank[4*set+(hand[set]++&3)];
        fall.release(site,seed,cell);
        return fall;
    }
    static bool resolvedIce(){
        static const bool enabled=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        return enabled;
    }
    void icefall(const Source& site,D origin,double cell,double fade){
        if(site.tier<1)return;
        double slope=length(site.slope);
        double slopeFactor=smoothD((slope-0.426)/0.258);
        if(slopeFactor<.0001)return;
        double time=std::sqrt(cell/glacierGravity),speed=cell/time;
        // A release requires a fracture, not just steep ground. The
        // cryosphere's degree-two stress source loads twice per tide
        // (sim/cryosphere.hpp::tide). 8 x 32 air seconds per 6.4 s.
        // Cell size sets the transit time of debris, never the supply.
        constexpr double period=.5*86473./40.;
        double epoch=view.preciseTime()/period+sample01(site.seed+143);
        double age=(epoch-std::floor(epoch))*period;
        if(age>5.33*time)return;
        if(!glaciology::valid())return;
        const auto sheet=glaciology::sample(V(site.up.single()),view.preciseTime());
        // Aperture already carries the reservoir and local yield test.
        // Limit the mobile section by the open, loaded share of the
        // fracture. Welded ice can still carry wind-driven snow.
        slopeFactor*=satD(lane(sheet.aperture))*satD(lane(sheet.stress));
        if(slopeFactor<.0001)return;
        unsigned tag=site.seed+uint32_t(int64_t(std::floor(epoch)))*0x60bba755u;
        const auto& fall=slide(site,tag,cell);
        if(fall.span<time*.28||age>fall.span+2.56*time)return;
        const double release=slopeFactor*smoothD((fall.drop/cell-.022)*7.19);
        double amplitude=fade*release;
        if(amplitude<.0001)return;
        double lit=driftMode()?0.:driftLight(site,cell);
        auto air=transport::Wind::read(4,site.up,site.slope,cell,view.preciseTime());
        ++falls;
        D up=site.up;
        auto rnd=[&](unsigned q){return sample01(tag+q);};
        // The dense head breaks into independently rotating angular
        // pieces. Staggered release times stretch the falling stream.
        for(int i=0;i<9;++i){
            unsigned k=617u+i*53u;
            double moved=age-(i*.049+.074*rnd(k+9))*time;
            double f=moved/fall.span;
            double alpha=amplitude*smoothD(f*15.)*smoothD((1.-f)*5.68);
            // Slope and drop set the supply of solid ice. A fractured head
            // emerges, then sheds solid material into the powder. Allocate
            // that time-dependent cross section to the actual facets.
            const bool solid=resolvedIce();
            if(solid?alpha<=0.:alpha<.0001)continue;
            auto hit=fall.atTime(moved,false);
            double r=fall.size*(i==0?1.13:.213+.566*rnd(k+1));
            if(solid){
                r*=std::sqrt(release*smoothD(f*15.)*smoothD((1.-f)*5.68));
                if(r<.00001)continue;
                alpha=fade;
            }
            double spin=rnd(k+5)*shadeworld::tau+
                        moved*(.84+3.77*rnd(k+2))*speed/cell;
            double theta=shadeworld::tau*rnd(k+7);
            D tangent=fall.forward*std::cos(theta)+fall.side*std::sin(theta);
            D normal=tangent*std::cos(spin)+up*std::sin(spin);
            D y=up.cross(tangent);
            double secondary=rnd(k+3)*shadeworld::tau-spin*.617;
            D arm=y*std::cos(secondary)+normal.cross(y)*std::sin(secondary);
            D drift=fall.side*(fall.size*(rnd(k)-.5)*(1.43+3.37*f));
            double hop=std::sin(shadeworld::tau*(f*.5));
            D lift=up*((r-fall.size)*.673+fall.size*hop*(.12+1.36*rnd(k+8)));
            D pos;
            if(iceplates::enabled){
                D center=hit.center+drift+lift,radial=center.unit();
                double height=Icefall::bearing(radial,normal,arm,rnd(k+4),r);
                Icefall::contact(center,radial,height);
                pos=center-eye;
            }else pos=hit.center-eye+drift+lift;
            alpha*=smoothD((2.73-length(pos-origin)/cell)*3.47);
            if(alpha<.0001)continue;
            size_t before=parcels.size();
            double extent=2.71*r;
            D tint=D{.617,.878,.96}*(.864+.271*rnd(k+13));
            add(pos,normal,extent,extent,alpha,tint,snow.fog,lit,-3,rnd(k+4),moved);
            if(before==parcels.size())continue;
            parcels.back().facet={normal.single(),arm.single(),float(r)};
        }
        // Deposition into the turbulent wake. The entraining powder
        // expands while the dense head runs ahead. Drag relaxes toward
        // the local wind sampled at the release site.
        for(int i=0;i<14;++i){
            unsigned k=1199u+i*43u;
            double released=(i+.07+.66*rnd(k))*fall.span/14.;
            double t=age-released;
            if(t<=0||t>=2.55*time)continue;
            auto state=fall.atTime(released);
            double near=smoothD((.126-state.clearance/cell)/.121);
            if(near<=.0001)continue;
            double phase=t/time;
            double activity=near*smoothD(11.*phase)*smoothD((2.55-phase)*1.12);
            double impact=satD(.27+state.hit*2.41/speed+.702*length(state.velocity)/speed);
            double initial=fall.size*(0.716+.85*rnd(k+2));
            double life=.32*time;
            double lag=-life*std::expm1(-t/life);
            double drag=.68*cell/(.001+length(air.speed));
            double travel=-drag*std::expm1(-(t-lag)/drag);
            D advected=state.velocity*(.74*lag)+air.speed*(.684*travel);
            D dir=state.velocity+air.speed*.26;
            double spread=.071*length(advected)+.067*speed*lag+.041*speed*t;
            double width=initial+spread*(.641+.41*rnd(k+3));
            D lateral=fall.side*((.44+rnd(k+4))*(rnd(k+1)-.5)*width);
            double lift=width*(.43+.647*rnd(k+6))+.137*speed*lag;
            D p=state.center-eye+advected+lateral+up*lift;

            double mass=amplitude*activity*impact*1.31*(initial*initial)/(width*width);
            mass*=smoothD((2.91-(length(p-origin)+1.55*width)/cell)*3.47);
            D scattering{.83,.894,.947};
            add(p,dir,width,width*1.44,mass,scattering,snow.fog*(.80+.19*satD(impact)),lit,1.21,rnd(k+7),phase);
        }
    }
    static bool layeredIce(){
        static const bool enabled=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        return resolvedIce()&&enabled;
    }
    // A grazing shard can leave most of this pixel uncovered. Keep the
    // surfaces behind the first pair in depth order independently per ray.
    struct IceLayers {
        struct Surface {F distance,weight;V light;};
        Surface near[4];
        std::vector<Surface> far;
        unsigned count=0;
        Surface& at(unsigned j){return j<4?near[j]:far[j-4];}
        void insert(F d,F w,V light,F limit){
            auto live=w>0;
            Surface q{sel(live,d,limit),w,sel(live,light,V(0))};
            for(unsigned j=0;j<count;j++){
                auto& s=at(j);
                auto before=q.distance<s.distance;
                Surface next{sel(before,s.distance,q.distance),
                             sel(before,s.weight,q.weight),
                             sel(before,s.light,q.light)};
                s={sel(before,q.distance,s.distance),sel(before,q.weight,s.weight),
                   sel(before,q.light,s.light)};
                q=next;
                if(!any(q.weight>0))return;
            }
            if(count<4)near[count]=q;
            else far.push_back(q);
            ++count;
        }
        void integrate(V& ground,F& weighted,F& opacity){
            for(unsigned j=count;j;--j){
                const auto& s=at(j-1);
                ground=mix(ground,s.light,s.weight);
                weighted=weighted*(1-s.weight)+s.distance*s.weight;
                opacity=opacity*(1-s.weight)+s.weight;
            }
        }
    };
    unsigned falls=0;
    // Intersect a convex ice fragment as clipped slabs in the
    // tumbling local basis. Preserve the active entry face and the
    // optical path between entry and exit, including the near plane.
    IN_LOFT F shards(int x,int y,V d,F pixel,V& color,F& depth)const
#ifdef PART_LOFT
    {
        if(rubble.empty())return 0;
        const auto& group=rubble[(y/binHeight)*width+x/binWidth];
        if(group.empty())return 0;
        F limit=depth*1.e6f;
        F nearest=limit,coverage=0,shadow=0;
        F next=limit,secondary=0;
        const bool stacked=layeredIce();
        IceLayers deeper;
        V front(0),behindLayer(0),sun=key();
        for(unsigned id:group){
            const auto& p=parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(limit>p.lower))continue;
            V center(p.center);
            F r=p.facet.radius;
            F t=dot(d,center);
            F pixelSize=hi(.00002f,t*pixel);
            V q=d*t-center;
            F gap=dot(q,q);
            V a(p.facet.normal),b(p.facet.arm),c=cross(a,b);
            // One tumbling polytope for the camera, solar contact
            // and internally refracted exit. Every span is in radii.
            auto facets=[&](auto cut){
                cut(a,.618f+.308f*p.phase);cut(b,1.f);cut(c,.534f+.274f*p.phase);
                cut(a*.754f+b*.577f+c*.314f,.961f);
                cut(b*.649f-a*.619f+c*.441f,.889f);
                cut(c*.751f+a*.648f-b*.127f,.798f);
                cut(a*.332f+b*.471f-c*.817f,.743f);
            };
            auto near=absF(limit-t)<r*2.7f;
            if(any(near)){
                // Short penumbra from the moving mass. Limit the
                // contact term to its finite support inside each bin.
                V ray=center-d*limit;
                F behind=dot(ray,sun);
                F d2=dot(ray,ray);
                F aperture=smooth(7.21f,1.144f,d2/sq(r))*smooth(-.173f,.54f,behind/r);
                if(any(near&(aperture>0.f))){
                    F enter=0.f,leave=behind+2.f*r;
                    facets([&](V axis,float span){
                        const F v=dot(sun,axis),z=dot(ray,axis);
                        const F inv=1.f/signCopy(hi(.000001f,absF(v)),v);
                        const F size=signCopy(span*r,v);
                        enter=hi(enter,(z-size)*inv);
                        leave=lo(leave,(z+size)*inv);
                    });
                    F penumbra=hi(.00001f,limit*pixel)+hi(0.f,behind)*shadeworld::sourceRadius();
                    F umbra=smooth(0.f,2.f,(leave-enter)/penumbra);
                    shadow=hi(shadow,mask(umbra*aperture*p.depth*exposureOf(id),near));
                }
            }
            F reach=stacked?limit:next;
            auto active=(gap<sq(1.62f*r+pixelSize))&(t> -1.62f*r)&(t<reach+1.62f*r);
            if(!any(active))continue;
            V face(0);
            F loT=-2*r,hiT=2*r;
            auto cut=[&](V n,float span){
                F cosine=dot(d,n),origin=dot(q,n);
                F inverse=1/signCopy(hi(.000001f,absF(cosine)),cosine);
                F entry=(-origin-signCopy(span*r,cosine))*inverse;
                F exit=(-origin+signCopy(span*r,cosine))*inverse;
                face=sel(entry>loT,n*(-signCopy(1,cosine)),face);
                loT=hi(loT,entry);hiT=lo(hiT,exit);
            };
            facets(cut);
            F start=hi(0,t+loT),end=lo(t+hiT,limit);
            F width=hi(.00001f,pixelSize);
            F alpha=smooth(-.59f,.93f,(end-start)/width)*p.depth;
            alpha=alpha*smooth(-.014f,.081f,(t+loT)/r);
            alpha=mask(alpha,active&(end>0)&(start<reach));
            if(!any(alpha>0))continue;
            // Bulk ice. Refract at the entry facet then measure the
            // actual chord to the first exit facet. Sample two internal
            // fracture planes in the tumbling block's own coordinates.
            V inside=iceflow::inward(d,face);
            V startAt=(q+d*(start-t))*(1/r);
            F travel=3;
            V opposite(0);
            auto endPlane=[&](V n,float span){
                F cosine=dot(inside,n);
                F gap=span-signCopy(1,cosine)*dot(n,startAt);
                F distance=gap/hi(.00001f,absF(cosine));
                opposite=sel(distance<travel,n*signCopy(1,cosine),opposite);
                travel=lo(travel,distance);
            };
            facets(endPlane);
            travel=hi(0,travel);
            V route(dot(inside,a),dot(inside,b),dot(inside,c));
            V local(dot(startAt,a),dot(startAt,b),dot(startAt,c));
            F cone=width/r;
            float seed=p.phase;
            F stripe=noise(local*3.13f+V(seed))*.218f;
            F chips=noise(local*13.8f)*smooth(.17f,.037f,cone);
            auto crack=[&](V n,float bias){
                F side=dot(n,route);
                F at=(bias-dot(n,local))/signCopy(hi(.003f,absF(side)),side);
                F edge=.014f+cone;
                F score=smooth(-1,1,at/edge)*smooth(-1,1,(travel-at)/edge);
                F veins=noise((local+route*lo(travel,hi(0,at)))*7.33f);
                return score*sat(.42f+veins)*smooth(.47f,.037f,cone);
            };
            F bands=crack(V(.687f,.71f,.167f),.561f*seed-.28f)+
                    .67f*crack(V(-.391f,.16f,.907f),.33f-.49f*seed);
            F grain=sat(.37f+.237f*seed+stripe+.23f*chips+.42f*bands);
            F rough=smooth(.68f,.147f,cone);
            F particles=.043f+0.808f*sq(grain);
            F mu=sat(-dot(face,d));
            F reflection=iceflow::fresnel(mu);
            F exitAngle=sat(dot(opposite,inside));
            F escape=smooth(.609f,.698f,exitAngle);
            F length=travel*r*(1.646f-.646f*escape);
            auto slab=iceflow::slab(particles,hi(.00001f,length),.026f+.094f*grain);
            const float light=exposureOf(id);
            F source=light;
            V haze=V(.458f,.692f,.843f)*(.153f+.84f*light);
            // The incident and return fields sample the same weather
            // as the opaque surface. Fill the lower hemisphere with the
            // cold ground bounce of illuminated snow.
            V up(overcast.zenith);
            V tint=V(p.ambient);
            V floor=tint+V(.541f,.692f,.801f)*(.512f*source);
            auto received=[&](V n){
                F slope=sat(.5f-.5f*dot(n,up));
                V sky=overcast.ambient(n);
                V diffuse=sky+floor*(.138f+.714f*slope);
                return diffuse+V(.891f,.908f,.941f)*(source*sat(dot(n,sun)));
            };
            V direct=received(face);
            V bounce=received(opposite);
            V through=iceflow::linear(color);
            V back=mix(bounce*V(.314f,.783f,.941f),through,escape*.816f);
            if(resolvedIce()){
                // A background sample belongs to the unrefracted ray.
                // Reuse it only if both the exit direction and the lateral
                // displacement fit its detector footprint. Otherwise use
                // the atmospheric and ground return in the outgoing cone.
                constexpr float eta=1.3106f;
                V n=opposite*(1.f/sqrtF(hi(1.e-10f,dot(opposite,opposite))));
                F incidence=sat(dot(n,inside));
                F tangent2=sq(eta)*(1.f-sq(incidence));
                F cosine=sqrtF(hi(0.f,1.f-tangent2));
                V transmitted=inside*eta+n*(cosine-eta*incidence);
                transmitted=transmitted*(1.f/sqrtF(hi(1.e-10f,dot(transmitted,transmitted))));
                V angle=cross(transmitted,d);
                V shift=cross(inside,d)*(travel*r);
                F angle2=dot(angle,angle),shift2=dot(shift,shift);
                F aligned=smooth(1.f,.04f,angle2/hi(1.e-14f,sq(pixel))+shift2/sq(width));
                aligned=mask(aligned,dot(transmitted,d)>0.f);
                V sky=overcast.specular(transmitted,sat(.084f+.32f*grain+.21f*cone));
                V incident=mix(floor,sky,smooth(-.21f,.31f,dot(transmitted,up)));
                V clear=mix(incident,through,aligned);
                back=mix(bounce*V(.314f,.783f,.941f),clear,escape*(.816f*smooth(1.f,.88f,tangent2)));
            }
            V bulk=slab.reflectance*direct+(slab.transmittance-slab.clear)*bounce+slab.clear*back;
            V diffuse=V(p.flux)*(bulk+V(.017f,.103f,.177f)*(.226f+.774f*source));
            F crust=sat(.28f+.47f*bands+.18f*chips+.53f*stripe);
            F lobe=.076f+.169f*crust+.114f*(1-rough);
            V reflected=d+face*(2*mu);
            V paint=mix(floor,overcast.specular(reflected,lobe),
                        smooth(-.12f,.217f,dot(reflected,up)));
            F shine=skylight::solar(sun,-d,face,lobe,.107f*sq(sat(cone)),.0181f);
            V frost=direct*V(.91f,.96f,1.03f)*(.69f+.27f*grain);
            V lobes=mix(mix(diffuse,frost,crust*rough),paint,reflection);
            lobes=lobes+V(1.11f,1.06f,.94f)*(shine*source);
            V object=iceflow::display(lobes);
            object=mix(object,haze,.41f*sat(start/(1730.f+start)));
            // Keep the two nearest layers independent of enumeration
            // order. Fading a foreground piece can reveal its neighbour.
            auto hit=alpha>0;
            if(stacked){
                // If this sample enters the leading pair, its displaced
                // neighbour still covers any gaps in front of it.
                hit=hit&(start<next);
                F weight=sel(hit,secondary,alpha);
                if(any(weight>0))deeper.insert(sel(hit,next,start),weight,sel(hit,behindLayer,object),limit);
            }
            auto first=hit&(start<nearest);
            next=sel(first,nearest,sel(hit,start,next));
            secondary=sel(first,coverage,sel(hit,alpha,secondary));
            behindLayer=sel(first,front,sel(hit,object,behindLayer));
            nearest=sel(first,start,nearest);
            coverage=sel(first,alpha,coverage);
            front=sel(first,object,front);
        }
        V ground=color*(1-.37f*shadow);
        F weighted=0,opacity=0;
        if(deeper.count)deeper.integrate(ground,weighted,opacity);
        color=mix(mix(ground,behindLayer,secondary),front,coverage);
        // Match the first moment of optical blockage for fine snow
        // and entrained powder around the two opaque surfaces.
        F rear=secondary*(1-coverage);
        F alpha=coverage+rear;
        depth=mix(nearest,next,rear/hi(.00001f,alpha));
        if(deeper.count){
            F remaining=(1-coverage)*(1-secondary);
            F total=sat(alpha+remaining*opacity);
            F moment=nearest*coverage+next*rear+remaining*weighted;
            depth=sel(remaining*opacity>0,moment/hi(.00001f,total),depth);
            alpha=total;
        }
        return alpha;
    }
#else
    ;
#endif
