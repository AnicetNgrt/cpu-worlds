#pragma once
// Inside loft::Air. A water-filled crack emerges in a valley of the
// *same* Freudenthal field as the visible and collision ice. Projecting
// a 3-D lattice here keeps the sites fixed when chart axes change.
    unsigned waterStart=0,waterEnd=0;
    // In optical-depth coordinates the first collision conditioned
    // on interacting within the column has mean 1 - T/(exp(T)-1).
    // Fit its fraction as 1/(T+2/P(T)) to preserve both limits. Use
    // a fourth-root coordinate to invert the truncated kernel CDF.
    static inline F interaction(F a,F b,F t){
        F x=lo(32.f,t);
        F p=1.f+x*(.331683624f+x*(.0920121995f+x*(.00244218387f+
            x*(.0125754732f+x*(-.00262249825f+.000416318324f*x)))));
        F u=1.f/(t+2.f/p);
        F target=mix(cumulative(a),cumulative(b),u);
        F z=sqrtF(sqrtF(hi(0.f,1.f-2.f*absF(target))));
        F y=z*(.178511605f+z*(1.918411f+z*(-4.25830041f+
            z*(6.76834977f+z*(-5.45205049f+1.84507852f*z)))));
        F signedY=sel(target>0.f,1.f-y,y-1.f);
        return hi(a,lo(b,signedY));
    }
    IceShadow iceShadow;
    // The projected optical hierarchy is also the receiver of the
    // plume's own light. Query positions in full lane groups, restoring
    // the local self term which the visible chord handles in detail.
    void sunlightOnIce(){
        iceShadow.prepare();
        if(iceShadow.nodes.empty())return;
        constexpr unsigned lanes=sizeof(F)/sizeof(float);
        Frame light;
        light.id=4;light.now=view.time;light.r=float(planets[4][0]*1.e6);
        for(unsigned first=waterStart;first<waterEnd;first+=lanes){
            unsigned count=std::min(waterEnd-first,lanes);
            alignas(64) float x[lanes],y[lanes],z[lanes],h[lanes],self[lanes];
            for(unsigned i=0;i<lanes;i++){
                auto& p=parcels[first+std::min(i,count-1)];
                x[i]=p.center.x;y[i]=p.center.y;z[i]=p.center.z;
                h[i]=float(length(point(p.center)+eye)-double(light.r));
                self[i]=std::min(1.43f,.5f*p.depth*p.invBeam);
            }
            auto load=[](const float* a){F v;std::memcpy(&v,a,sizeof(F));return v;};
            V q(load(x),load(y),load(z));
            V n=norm(q+V(eye.single()));
            F solar=skylight::directFar(light,n,load(h));
            F tr=sq(iceShadow.integrate<3>(q,F(1.f)));
            F restore=load(self);
            F indirect=lo(1.f,tr*(1.f+restore*(1.f+restore*(.5f+.211f*restore))));
            F lit=(.19f+.81f*indirect)*solar;
            std::memcpy(x,&lit,sizeof(F));
            for(unsigned i=0;i<count;i++)parcels[first+i].light*=x[i];
        }
    }
    struct Throat {
        D n,gradient;
        double gap,stress;
        static Throat at(D n,int k,double r){
            // Carry value and body-space derivative through each parent
            // warp. Only this level needs the unreduced fracture phase.
            D p=n*r,prior{0,0,0};
            double previous=0;
            for(int j=0;;++j){
                const auto& base=basis[j];
                double w=wavelength[j]<0?-wavelength[j]*r:wavelength[j];
                D ax{base[0],base[1],base[2]},ay{base[3],base[4],base[5]},az{base[6],base[7],base[8]};
                double u=p.scalar(ax)/w+.391*previous;
                double v=p.scalar(ay)/w-.277*previous;
                double l=p.scalar(az)/w+.197*previous;
                double x=std::floor(u),y=std::floor(v),z=std::floor(l);
                const uint32_t hash=uint32_t(int64_t(x))*pitchX+uint32_t(int64_t(y))*pitchY+
                    uint32_t(int64_t(z))*pitchZ+uint32_t(int(planets[4][3])+j*231)*0x29184e6du;
                x=u-x;y=v-y;z=l-z;
                auto world=[&](double dx,double dy,double dz){
                    return (ax*dx+ay*dy+az*dz)*(1./w)+prior*(.391*dx-.277*dy+.197*dz);
                };
                if(j<k){
                    auto s=scalar(types[4][j],hash,x,y,z);
                    previous=s.h;
                    prior=world(s.u,s.v,s.w);
                    continue;
                }
                auto baseField=scalar(0,hash,x,y,z);
                const uint32_t seed=hash+pitchZ;
                double a=corner(hash),b=corner(hash+pitchX),c=corner(hash+pitchY),d=corner(hash+pitchX+pitchY);
                double e=corner(seed),f=corner(seed+pitchX),g=corner(seed+pitchY),h=corner(seed+pitchX+pitchY);
                double tx=x>y?(x>z?b-a:f-e):(x>z?d-c:h-g);
                double ty=x>y?(y>z?d-b:h-f):(y>z?c-a:g-e);
                double tz=x>z?(y>z?h-d:f-b):(y>z?g-c:e-a);
                double diff=a+x*tx+y*ty+z*tz-baseField.h;
                double mix=k==4?.772:k==6?.691:.897;
                double gap=baseField.h+mix*diff;
                double t=satD(.476+.197*baseField.h+3.127*diff);
                double stress=t*t*(3.-2.*t);
                double side=k==8?.147*6.*t*(1.-t):0.;
                double hard=mix-3.127*side;
                double soft=1.-mix+(3.127-.197)*side;
                D grad=world(hard*tx+soft*baseField.u,
                             hard*ty+soft*baseField.v,
                             hard*tz+soft*baseField.w);
                gap+=k==4?-.014:k==6?.069:(.072-.147*stress);
                return {n,grad-n*grad.scalar(n),gap,stress};
            }
        }
        bool project(D initial,int k,double r,double limit){
            D p=initial;
            for(int i=0;i<8;i++){
                *this=at(p,k,r);
                double g=gradient.scalar(gradient);
                if(g*limit*limit<.000002)return false;
                if(std::abs(gap)<.00015)return true;
                double step=std::min(.71*limit,std::abs(gap)/std::sqrt(g));
                p=(p-gradient.unit()*(std::copysign(step,gap)/r)).unit();
                if(length(p-initial)*r>limit)return false;
            }
            return false;
        }
    };
    struct Crevasse {
        D location;
        unsigned key;
        int tier,count;
        struct Jet {Source source; D tangent;double gap,stress;};
        Jet taps[3];
        void locate(D point,int k,double r,unsigned seed){
            count=0;key=seed;tier=k;location=point;
            const double w=wavelength[k];
            Throat core;
            if(!core.project(point.unit(),k,r,.391*w))return;
            D along=core.n.cross(core.gradient).unit();
            for(int i=0;i<3;i++){
                auto site=core;
                if(i){
                    double offset=(.025+.039*sample01(seed+17+i))*(i==1?1.:-1.);
                    D p=(core.n+along*(w*offset/r)).unit();
                    if(!site.project(p,k,r,.044*w))continue;
                }
                auto& tap=taps[count++];
                tap.source.prepare(4,5-k/2,seed+i*0x7f4a7c15u,site.n,r);
                tap.tangent=site.n.cross(site.gradient).unit();
                tap.gap=site.gap;tap.stress=site.stress;
            }
        }
    };
    // A small fraction of the discharge leaves as cold entrained fragments.
    // Where a particle is resolved over the shutter, intersect the actual
    // tumbling ice shard. Blend continuously to the streak with the same
    // integrated cross section as motion or the pixel cone overtakes it.
    void spray(const Crevasse& site,D flow,double speed,double flux,double w,double lit){
        const auto& wall=site.taps[0];
        const auto& root=wall.source;
        D up=root.up,along=wall.tangent,across=along.cross(up);
        D origin=root.root-eye;
        double scale=.00617*std::pow(w/134.,.767);
        double reach=scale*3610.;
        if(length(origin)>reach*1.72+w*.637)return;
        constexpr double gravity=8.18,rho=916.7;
        constexpr int packets=184;
        double duration=1.044*speed/gravity,dt=duration/packets;
        double grainMass=4.18879020479*rho*scale*scale*scale;
        double amount=.117*flux*dt/grainMass;
        if(amount<.000021)return;
        double epoch=view.preciseTime()/dt+sample01(root.seed+16)*28.;
        double cycle=std::floor(epoch),part=epoch-cycle;
        for(int i=0;i<packets;i++){
            unsigned born=root.seed+uint32_t(int64_t(cycle)-i)*0xd6e8feb9u;
            auto rnd=[&](unsigned q){return sample01(born+q);};
            double weight=satD(amount*(.27+1.79*rnd(18)));
            double age=dt*(i+part);
            double size=.51+1.19*rnd(1);
            double radius=scale*size;
            double v0=speed*(.16+.364*rnd(3))/std::sqrt(.78+.18*size);
            double lifetime=std::min(duration,2.088*v0/gravity);
            double f=age/lifetime;
            if(f<=0||f>=1.)continue;
            double phase=sample01(root.seed+94)*32.;
            double clock=(view.preciseTime()-age)*gravity/speed;
            double release=.24+.76*smoothD(.37+.64*std::sin(3.21*clock+phase));
            weight*=release*smoothD(f*17.)*smoothD((1.-f)*5.1);
            if(weight<.00002)continue;
            double theta=rnd(4)*shadeworld::tau;
            D forward=along*std::cos(theta)+across*std::sin(theta);
            D launch=(up+forward*(.174+.557*rnd(2)))*v0;
            double slip=lifetime*(.731+1.06*size);
            D terminal=flow-up*(gravity*slip);
            double inertia=-slip*std::expm1(-age/slip);
            D originShift=along*(.0091*w*(rnd(8)-.5))+across*(.00311*w*(rnd(9)-.5));
            D offset=originShift+launch*inertia+terminal*(age-inertia);
            if(length(offset)>.63*w)continue;
            weight*=smoothD((.63-length(offset)/w)*13.)*smoothD(1.+offset.scalar(up)/(.008*w));
            D v=launch+(terminal-launch)*(inertia/slip);
            D pos=origin+offset;
            double distance=length(pos);
            weight*=smoothD((radius*3610.-distance)/(.278*radius*3610.));
            if(weight<.00008)continue;
            double projected=radius*lens/(distance+.0001);
            double shutter=1./127.;
            v=apparent(pos,v,shutter);
            double speedAcross=length(v.cross(pos))/(distance+.0001);
            double movement=speedAcross*shutter;
            double resolved=smoothD((projected-1.11)*.693)*smoothD((2.29-movement/radius)*.64);
            D tint=D{.771,.908,.976}*(.926+.174*rnd(12));
            if(resolved*weight>.00004){
                double spin=age*(3.74+4.37*rnd(15))+shadeworld::tau*rnd(16);
                D face=up*std::cos(spin)+forward*std::sin(spin);
                D y=up.cross(forward);
                double roll=shadeworld::tau*rnd(17)-spin*.393;
                D arm=y*std::cos(roll)+face.cross(y)*std::sin(roll);
                size_t start=parcels.size();
                add(pos,face,radius*2.71,radius*2.71,resolved*weight,tint,snow.fog,lit,-3,rnd(14),age);
                if(start!=parcels.size())parcels.back().facet={face.single(),arm.single(),float(radius)};
            }
            if(resolved<1.){
                double width=radius*1.37;
                double length2=width*width+.75*shutter*shutter*v.scalar(v);
                double extent=std::sqrt(length2);
                double cover=weight*(1.-resolved)*width/extent;
                add(pos,v,width,extent,cover,tint,snow.fog,lit,0,rnd(31),age);
            }
        }
    }

    // Pressure and fault aperture control the available mass. Ice with
    // different wall-contact histories leaves the slot more slowly than
    // vapor. Gravity plus relaxation to the local wind have a closed-form
    // trajectory. The residence time and launch index do not depend on
    // the camera, frame cadence or receipt of new climate checkpoints.
    void discharge(const Crevasse& site,double fade){
        const auto& root=site.taps[0].source;
        auto sheet=glaciology::sample(V(root.up.single()),view.preciseTime());
        double supply=lane(sheet.discharge)*1.e-6;

        double pressure=lane(sheet.pressure);
        double gate=lane(sheet.aperture);
        double stress=lane(sheet.stress);
        double aperture=smoothD((gate+.32*stress-.42*sample01(site.key+11))/.251);
        double w=wavelength[site.tier];
        double damage=site.taps[0].stress;
        double rupture=smoothD((damage-.124)/.52);
        double fault=smoothD((.694+.307*damage-sample01(site.key+11))/.396);
        double hydraulic=(.12+.83*aperture+.29*pressure)*rupture*fault;
        if(hydraulic<.00031)return;
        // The mouths remain exposed as the reservoir empties. A
        // narrow dark trench and a redeposited frost rim follow the
        // actual tangent of the split. Width is the hydraulic nozzle.
        for(int bank=0;bank<site.count;bank++){
            const auto& tap=site.taps[bank];
            const auto& s=tap.source;
            double radius=bank==0?w*(.00393+.00526*sample01(s.seed+37)):w*.00393;
            D center=s.root-eye;
            double fade=smoothD((72.-length(center)/radius)*.03125)*fault*rupture;
            if(fade<=0.)continue;
            iceShadow.marks.push_back({center.single(),tap.tangent.single(),
                tap.tangent.cross(s.up).single(),float(1./radius),float(fade)});
        }
        if(supply<1.e-10)return;
        double area=w*w*(site.tier==4?3.7:site.tier==6?2.51:1.75);
        double flux=fade*supply*area*hydraulic*1.76;
        constexpr double gravity=8.18,rho=916.7;
        auto air=transport::Wind::read(4,root.up,root.slope,w,view.preciseTime());
        double speed=std::min(329.,std::sqrt(1.52*w*gravity)*(.674+.572*sample01(site.key+23)));
        double ageScale=speed/gravity;
        double drive=length(air.speed);
        D flow=air.speed*std::min(1.,.452*speed/(drive+.0001));
        double day=smoothD((root.up.scalar(shadeworld::solar)+.126)*4.2);
        double mist=std::exp(-length(root.root-eye)/35400.);
        // Every plume casts the same shadow, including those outside
        // the eye. Its own incident light is needed only by a receiver.
        const bool deferred=driftMode()==3;
        const size_t first=parcels.size();
        if(!deferred&&(root.direct<0||ephemeris::enabled()))root.direct=root.illumination(.097*w,.073*w);
        double direct=deferred?1.:root.direct;
        D sky=snow.fog*.966+D{.048,.079,.102}*(.11+.89*day);
        D albedo{.913,.936,.942};
        ++vents;
        spray(site,flow,speed,flux,w,direct);
        if(deferred)rise.resize(parcels.size()-waterStart,-1.);
        for(int bank=0;bank<site.count;bank++){
            const auto& tap=site.taps[bank];
            const auto& s=tap.source;
            D up=s.up,along=tap.tangent,transverse=along.cross(up);
            D origin=s.root-eye;
            bool vapor=bank==0;
            double v0=vapor?std::min(353.,1.7*speed):speed*(.22+.51*sample01(s.seed+5));
            double nozzle=w*(.00393+.00526*sample01(s.seed+37));
            double entrainment=.044+.032*sample01(s.seed+39);
            double slip=ageScale*(.9+1.47*sample01(s.seed+12));
            double end=vapor?2.16*ageScale:1.591*v0/gravity;
            int steps=vapor?25:17;
            double dt=end/steps;
            // The liquid core and cold vapor form continuous streams.
            // Quadrature sites are fixed on each streamline. The pulse
            // and its fine structure travel with the material instead.
            double phase=sample01(s.seed+7)*257.6;
            double bend=(sample01(s.seed+1)-.5)*.291+
                           (bank==1?.202:bank==2?-.202:0.);
            double tilt=(sample01(s.seed+8)-.5)*.149;
            double fraction=.062+.183*sample01(s.seed+49);
            double split=(vapor?.64:.58*fraction)*(.68+.74*tap.stress);
            double widening=.067+.064*sample01(s.seed+47);
            double plate=(11.9+22.72*sample01(s.seed+71))*(vapor?1.e-6:2.e-6);
            double serial=std::floor(view.preciseTime()/dt+phase);
            double partial=view.preciseTime()/dt+phase-serial;
            double opacity=1.5/(rho*plate);
            for(int i=0;i<steps;i++){
                double t=(i+(vapor?.5:partial))/steps;
                // Finer steps at the emerging throat. Integrate in
                // physical age using the Jacobian of this remapping.
                double step=dt*(.31+1.38*t);
                double age=t*(.31+.69*t)*end;
                double birth=view.preciseTime()-age;
                double pulse=.106+1.23*smoothD(.47+.428*std::sin(3.21*birth/ageScale+sample01(site.key+94)*32.)+
                                        .318*std::sin(6.01*birth/ageScale+sample01(s.seed+13)*82.));
                double at=birth/ageScale;
                double roll=.5*std::sin(at*5.976+phase)+.5*std::sin(at*8.227+2.7*phase);
                double shake=std::sin(at*9.472+3.1*phase);
                D offset,v;
                double radius,extent,life;
                if(vapor){
                    // Conserved axial momentum of a round turbulent
                    // jet. For opening b=b0+2*alpha*s and b*U=b0*U0,
                    // the distance and wind lag are analytic in age.
                    double b=std::sqrt(nozzle*(nozzle+4.*entrainment*v0*age));
                    double s=2.*nozzle*v0*age/(nozzle+b);
                    double lag=age-s/v0;
                    double speed=nozzle*v0/b;
                    double twist=std::sin(14.32*at+phase)*.34+.66*roll;
                    D axis=(up+along*(bend+.047*twist)+transverse*(tilt+.028*shake)).unit();
                    double settle=.082+.57*sample01(site.key+51);
                    D drift=flow-up*settle;
                    offset=axis*s+drift*lag;
                    v=axis*speed+drift*(1.-speed/v0);
                    radius=1.71*b*(1.+.129*twist);
                    extent=std::max(radius,1.58*length(v)*step);
                    life=smoothD((1.-t)*2.29);
                }else{
                    // The denser grains separate from the entrained
                    // carrier. Their finite relaxation gives a fan of
                    // ballistic arcs rather than a single plume axis.
                    uint32_t born=s.seed+uint32_t(int64_t(serial)-i)*0xd6e8feb9u;
                    auto rnd=[&](unsigned q){return sample01(born+q);};
                    double lift=v0*(.82+.243*rnd(2)+.076*roll);
                    D launch=(up+along*(bend+roll*.068+.161*(rnd(3)-.5))+
                            transverse*(tilt+shake*.031+.128*(rnd(4)-.5)))*lift;
                    D terminal=flow-up*(gravity*slip);
                    double inertia=-slip*std::expm1(-age/slip);
                    offset=launch*inertia+terminal*(age-inertia);
                    v=launch+(terminal-launch)*(inertia/slip);
                    life=smoothD(t*18.)*smoothD((1.-t)*2.71)*smoothD(1.+6.*offset.scalar(up)/w);
                    radius=(w*.00393+widening*v0*inertia)*(.741+.51*rnd(5)+.19*roll+.76*t*t);
                    extent=std::max(radius,1.13*length(v)*step);
                }
                double height=offset.scalar(up);
                if(life<=0)continue;
                double mass=flux*split*step*pulse*life*(1.+.197*shake);
                // The projected kernel (1-r^2)^(5/2) integrates to
                // 2*pi*a*b/7. Extinction area therefore tracks ice mass.
                double depth=mass*opacity*1.114084602/(radius*extent);
                double fractionLit=smoothD(3.47*height/w);
                double lit=deferred?1.:direct+(.98*day-direct)*fractionLit;
                size_t before=parcels.size();
                if(day>0.)iceShadow.add(origin+offset,v.unit(),radius,extent/radius,depth);
                add(origin+offset,v,radius,extent,depth*mist,albedo,sky,lit,vapor?.961:.781,
                    sample01(s.seed+41)+.073*std::cos(phase-1.717*at),
                    1.77*std::sin(phase-1.717*at));
                if(deferred&&parcels.size()!=before)rise.push_back(fractionLit);
            }
        }
        if(deferred&&first!=parcels.size())rays.push_back({root,w,first,parcels.size(),true,.98*day});
    }
    void curtains(double r){
        waterStart=unsigned(parcels.size());
        D ground=eye.unit()*r;
        for(int k: {4,6,8}){
            double w=wavelength[k];
            if(length(eye)>r+17800.+5.*w)continue;
            double step=.893*w;
            int x=int(std::floor(ground.x/step)),y=int(std::floor(ground.y/step)),z=int(std::floor(ground.z/step));
            constexpr int reach=7;
            for(int l=z-reach;l<=z+reach;l++)
            for(int j=y-reach;j<=y+reach;j++)
            for(int i=x-reach;i<=x+reach;i++){
                unsigned seed=unsigned(i)*pitchX+unsigned(j)*pitchY+unsigned(l)*pitchZ+unsigned(23+k*157)*0x9b148c61u;
                if(sample01(seed)>.482)continue;
                auto at=[&](int dim,int index){return (index+.105+.79*sample01(seed+dim))*step;};
                D p{at(1,i),at(2,j),at(3,l)};
                double norm=length(p);
                if(std::abs(norm-r)>.43*step)continue;
                double dist=length(ground-p*(r/norm));
                if(dist>5.46*w)continue;
                thread_local auto memo=std::make_unique<Crevasse[]>(512);
                auto& site=memo[mixHash(seed)&511];
                if(site.key!=seed||site.tier!=k||site.location.x!=p.x||site.location.y!=p.y||site.location.z!=p.z)
                    site.locate(p,k,r,seed);
                if(!site.count)continue;
                D origin=site.taps[0].source.root-eye;
                double fade=smoothD((4.92-length(origin)/w)*.63);
                if(fade==0)continue;
                // A plume outside the camera can still shadow a
                // visible ridge. The caster set is view independent.
                discharge(site,fade);
            }
        }
        waterEnd=unsigned(parcels.size());
        sunlightOnIce();
    }
